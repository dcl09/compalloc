#include "RegisterAllocator.h"
#include <unordered_map>

RegisterAllocator::RegisterAllocator(AllocationData &parsedData)
    : data(parsedData) {
  buildInterferenceGraph();
}

void RegisterAllocator::buildInterferenceGraph() {
  // Limpar vértices antigos para prevenir Memory Leak
  for (Vertex<int> *v : originalGraph.getVertexSet()) {
    delete v;
  }
  Graph<int> emptyGraph;
  this->originalGraph = emptyGraph;

  // Cada nó do grafo é identificado pelo id da Web.
  for (auto w : data.webs) {
    originalGraph.addVertex(w.id);
  }
  // Iteramos por todos as webs e criamos arestas
  for (int i = 0; i < data.webs.size(); i++) {
    for (int j = i + 1; j < data.webs.size(); j++) {
      if (data.webs[i].interferesWidth(data.webs[j])) {
        originalGraph.addBidirectionalEdge(data.webs[i].id, data.webs[j].id,
                                           1.0);
      }
    }
  }
}

void RegisterAllocator::execute() {
  std::string alg = data.config.algorithm;
  int k = data.config.algorithmParam;
  int n = data.config.numRegisters;

  bool success = false;
  if (alg == "basic") {
    success = runBasicAllocation();
  } else if (alg == "spilling") {
    success = runSpillingAllocation(k);
  } else if (alg == "splitting") {
    success = runSplittingAllocation(k);
  }

  // Se falhou, atualiza todas as webs para "M"
  if (!success) {
    for (auto &web : data.webs) {
      web.assignment = "M";
    }
  }
}

int RegisterAllocator::getActiveDegree(Vertex<int> *v) {
  int degree = 0;
  for (Edge<int> *e : v->getAdj()) {
    if (e->getDest()->isActive()) {
      degree++;
    }
  }
  return degree;
}

void RegisterAllocator::simplifyGraph(int N) {
  // Limpa a stack
  while (!this->simplifyStack.empty()) {
    this->simplifyStack.pop();
  }

  bool nodeRemoved = true;
  while (nodeRemoved) {
    nodeRemoved = false;
    for (Vertex<int> *v : originalGraph.getVertexSet()) {
      if (v->isActive() && getActiveDegree(v) < N) {
        int id = v->getInfo();
        this->simplifyStack.push(id);

        v->setActive(false);
        nodeRemoved = true;

        break;
      }
    }
  }
}

bool RegisterAllocator::runBasicAllocation() {
  int N = data.config.numRegisters;

  for (auto v : originalGraph.getVertexSet()) {
    v->setActive(true);
  }

  simplifyGraph(N);

  int activeCount = 0;
  for (auto v : originalGraph.getVertexSet()) {
    if (v->isActive())
      activeCount++;
  }

  if (activeCount > 0) {
    return false;
  }

  std::unordered_map<int, int> colorMap;

  while (!this->simplifyStack.empty()) {
    int currentId = this->simplifyStack.top();
    this->simplifyStack.pop();

    std::vector<bool> usedColors(N, false);
    Vertex<int> *originalNode = this->originalGraph.findVertex(currentId);

    originalNode->setActive(true);

    for (Edge<int> *edge : originalNode->getAdj()) {
      int neighborId = edge->getDest()->getInfo();

      if (edge->getDest()->isActive() &&
          colorMap.find(neighborId) != colorMap.end()) {
        int neighborColor = colorMap[neighborId];
        if (neighborColor < N) {
          usedColors[neighborColor] = true;
        }
      }
    }

    // Encontrar a primeira cor disponível
    int assignedColor = -1;
    for (int c = 0; c < N; ++c) {
      if (!usedColors[c]) {
        assignedColor = c;
        break;
      }
    }

    // Se não existir cor (não deverá ocorrer em grafos simplificados
    // corretamente)
    if (assignedColor == -1) {
      return false;
    }

    colorMap[currentId] = assignedColor;
  }

  // Atribuição de Registos
  for (Web &web : data.webs) {
    if (colorMap.find(web.id) != colorMap.end()) {
      web.assignment = "r" + std::to_string(colorMap[web.id]);
    } else {
      web.assignment = "M";
    }
  }

  return true;
}

bool RegisterAllocator::runSpillingAllocation(int K) {
  int N = data.config.numRegisters;
  std::set<int> spilledWebs;

  for (int spilled = 0; spilled < K; ++spilled) {
    for (auto v : originalGraph.getVertexSet()) {
      bool isSpilled = (spilledWebs.find(v->getInfo()) != spilledWebs.end());
      v->setActive(!isSpilled);
    }

    simplifyGraph(N);

    int activeCount = 0;
    for (auto v : originalGraph.getVertexSet()) {
      if (v->isActive())
        activeCount++;
    }

    if (activeCount == 0)
      break;

    int bestNode = -1, bestDegree = -1;
    for (Vertex<int> *v : originalGraph.getVertexSet()) {
      if (v->isActive()) {
        int degree = getActiveDegree(v);
        if (degree > bestDegree) {
          bestDegree = degree;
          bestNode = v->getInfo();
        }
      }
    }

    if (bestNode != -1)
      spilledWebs.insert(bestNode);
  }

  for (auto v : originalGraph.getVertexSet()) {
    bool isSpilled = (spilledWebs.find(v->getInfo()) != spilledWebs.end());
    v->setActive(!isSpilled);
  }

  simplifyGraph(N);

  for (auto v : originalGraph.getVertexSet()) {
    if (v->isActive())
      return false;
  }

  std::unordered_map<int, int> emptyMap;
  return assignColorsWithPrecolored(N, spilledWebs, emptyMap);
}

bool RegisterAllocator::runSplittingAllocation(int K) {
  int N = data.config.numRegisters;

  for (int splitAttempt = 0; splitAttempt < K; ++splitAttempt) {
    // Reset estado
    for (auto v : originalGraph.getVertexSet())
      v->setActive(true);

    simplifyGraph(N);

    // Senão existem vértices ativos, então é possível colorir tudo
    int activeCount = 0;
    for (auto v : originalGraph.getVertexSet()) {
      if (v->isActive())
        activeCount++;
    }

    if (activeCount == 0) {
      return runBasicAllocation();
    }

    // Procura o nó problemático com o MAIOR GRAU DINÂMICO
    int maxDegree = -1;
    int maxGlobalGap = 0;
    std::set<int>::const_iterator initMaxGap;
    int nWeb = -1;

    for (auto v : originalGraph.getVertexSet()) {
      if (v->isActive()) {
        int degree = getActiveDegree(v);

        if (degree >= maxDegree) {
          int maxGap = 0;
          auto currentGap =
              data.webs[v->getInfo()].longest_dead_interval(maxGap);

          if (degree > maxDegree ||
              (degree == maxDegree && maxGap > maxGlobalGap)) {
            maxDegree = degree;
            maxGlobalGap = maxGap;
            initMaxGap = currentGap;
            nWeb = v->getInfo();
          }
        }
      }
    }

    // Se nenhum nó tem um gap válido, o splitting falha
    if (nWeb == -1 || maxGlobalGap == 0) {
      break;
    }

    Web &w = data.webs[nWeb];

    // Definir pontos da divisão da Web
    int pointL = *initMaxGap;
    int pointR = *std::next(initMaxGap);

    LiveRange emptyLr;
    Web novaWeb(data.webs.size(), w.varName, emptyLr);

    auto itLines = w.lines.lower_bound(pointR);
    novaWeb.lines.insert(itLines, w.lines.end());
    w.lines.erase(itLines, w.lines.end());

    auto itDefs = w.defs.lower_bound(pointR);
    novaWeb.defs.insert(itDefs, w.defs.end());
    w.defs.erase(itDefs, w.defs.end());

    auto itUses = w.uses.lower_bound(pointR);
    novaWeb.uses.insert(itUses, w.uses.end());
    w.uses.erase(itUses, w.uses.end());

    // Sinalizar início e fim das webs
    w.uses.insert(pointL);
    novaWeb.defs.insert(pointR);

    // Inserir a nova Web e reconstruir grafo de interferência
    data.webs.push_back(novaWeb);
    buildInterferenceGraph();
  }

  // Tentar colorir após todos os splits
  for (auto v : originalGraph.getVertexSet())
    v->setActive(true);
  simplifyGraph(N);

  int activeCount = 0;
  for (auto v : originalGraph.getVertexSet()) {
    if (v->isActive())
      activeCount++;
  }

  if (activeCount == 0) {
    return runBasicAllocation();
  }

  return false;
}

bool RegisterAllocator::runBacktracking(int K) {
  // A implementar no futuro
  return false;
}

bool RegisterAllocator::runHybridAllocation(int N) {
  std::set<int> alreadySplit;
  std::set<int> spilledWebs;

  while (true) {
    // 1. Reset do estado original: Reativar tudo, exceto o que já levou Spill
    // permanente
    for (auto v : originalGraph.getVertexSet()) {
      bool isSpilled = (spilledWebs.find(v->getInfo()) != spilledWebs.end());
      v->setActive(!isSpilled);
    }

    // 2. Simplificação Padrão (Oculta logicamente nós de grau < N)
    simplifyGraph(N);

    // Contar nós que continuam ativos (os nós difíceis)
    int remainingNodes = 0;
    for (auto v : originalGraph.getVertexSet()) {
      if (v->isActive())
        remainingNodes++;
    }

    // Se não há nós difíceis, podemos colorir de forma Greedy
    if (remainingNodes == 0) {
      std::unordered_map<int, int> emptyMap;
      return assignColorsWithPrecolored(N, spilledWebs, emptyMap);
    }

    // 3. Bifurcação de Densidade
    if (remainingNodes <= 20) {
      std::vector<int> hardNodes;
      for (auto v : originalGraph.getVertexSet()) {
        if (v->isActive())
          hardNodes.push_back(v->getInfo());
      }

      std::unordered_map<int, int> hardColors;
      if (solveBacktracking(hardNodes, 0, N, hardColors)) {
        return assignColorsWithPrecolored(N, spilledWebs, hardColors);
      }
    }

    // 4. Mecânica da Heurística (Redução de Pressão)
    int bestNode = -1;
    double minSpillCost = INF;

    for (auto v : originalGraph.getVertexSet()) {
      if (!v->isActive())
        continue; // Apenas avaliar nós que estão a causar bloqueio

      int id = v->getInfo();
      Web &w = data.webs[id];
      int degree = getActiveDegree(v); // O grau dinâmico é crucial aqui
      if (degree == 0)
        degree = 1;

      double cost = (double)(w.defs.size() + w.uses.size()) / degree;

      if (cost < minSpillCost) {
        minSpillCost = cost;
        bestNode = id;
      }
    }

    // 5. Avaliar viabilidade de Split
    int maxGap = 0;
    auto gapIt = data.webs[bestNode].longest_dead_interval(maxGap);

    if (maxGap > 1 && alreadySplit.find(bestNode) == alreadySplit.end()) {
      alreadySplit.insert(bestNode);

      int pointL = *gapIt;
      int pointR = *std::next(gapIt);

      Web &w = data.webs[bestNode];
      LiveRange emptyLr;
      Web novaWeb(data.webs.size(), w.varName, emptyLr);

      auto itLines = w.lines.lower_bound(pointR);
      novaWeb.lines.insert(itLines, w.lines.end());
      w.lines.erase(itLines, w.lines.end());

      auto itDefs = w.defs.lower_bound(pointR);
      novaWeb.defs.insert(itDefs, w.defs.end());
      w.defs.erase(itDefs, w.defs.end());

      auto itUses = w.uses.lower_bound(pointR);
      novaWeb.uses.insert(itUses, w.uses.end());
      w.uses.erase(itUses, w.uses.end());

      w.uses.insert(pointL);
      novaWeb.defs.insert(pointR);

      data.webs.push_back(novaWeb);
      alreadySplit.insert(novaWeb.id);

      // Reconstruir grafo e recomeçar
      buildInterferenceGraph();
    } else {
      // Spill cirúrgico imediato (na próxima iteração o nó já não será ativado)
      spilledWebs.insert(bestNode);
    }
  }
}

bool RegisterAllocator::solveBacktracking(
    const std::vector<int> &nodes, int idx, int N,
    std::unordered_map<int, int> &colors) {
  if (idx == nodes.size())
    return true;

  int nodeId = nodes[idx];
  Vertex<int> *v = originalGraph.findVertex(nodeId);

  // Tentar cada cor possível
  for (int c = 0; c < N; c++) {
    bool canColor = true;
    for (Edge<int> *edge : v->getAdj()) {
      int neighbor = edge->getDest()->getInfo();
      if (colors.find(neighbor) != colors.end() && colors[neighbor] == c) {
        canColor = false;
        break;
      }
    }

    if (canColor) {
      colors[nodeId] = c;
      if (solveBacktracking(nodes, idx + 1, N, colors)) {
        return true;
      }
      colors.erase(nodeId); // Backtrack
    }
  }
  return false;
}

bool RegisterAllocator::assignColorsWithPrecolored(
    int N, const std::set<int> &spilledWebs,
    std::unordered_map<int, int> colorMap) {

  // Limpar a pilha de simplificação e atribuir cores
  while (!this->simplifyStack.empty()) {
    int currentId = this->simplifyStack.top();
    this->simplifyStack.pop();

    std::vector<bool> usedColors(N, false);
    Vertex<int> *originalNode = this->originalGraph.findVertex(currentId);

    for (Edge<int> *edge : originalNode->getAdj()) {
      int neighborId = edge->getDest()->getInfo();
      if (colorMap.find(neighborId) != colorMap.end()) {
        usedColors[colorMap[neighborId]] = true;
      }
    }

    int assignedColor = -1;
    for (int c = 0; c < N; ++c) {
      if (!usedColors[c]) {
        assignedColor = c;
        break;
      }
    }

    if (assignedColor == -1)
      return false; // Falha de segurança, teoric. impossível aqui
    colorMap[currentId] = assignedColor;
  }

  // Escrever atribuição final nas webs globais
  for (Web &web : data.webs) {
    if (spilledWebs.count(web.id)) {
      web.assignment = "M";
    } else if (colorMap.find(web.id) != colorMap.end()) {
      web.assignment = "r" + std::to_string(colorMap[web.id]);
    } else {
      web.assignment = "M"; // Fallback por segurança
    }
  }

  return true;
}