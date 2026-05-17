#include "RegisterAllocator.h"
#include <unordered_map>

RegisterAllocator::RegisterAllocator(AllocationData &parsedData)
    : data(parsedData) {
  buildInterferenceGraph();
}

void RegisterAllocator::buildInterferenceGraph() {
  Graph<int> g;
  // Cada nó do grafo é identificado pelo id da Web.
  for (auto w : data.webs) {
    g.addVertex(w.id);
  }
  // Iteramos por todos as webs e criamos arestas, se 2 webs estão ativas no
  // mesmo momento
  for (int i = 0; i < data.webs.size(); i++) {
    for (int j = i + 1; j < data.webs.size(); j++) {
      if (data.webs[i].interferesWidth(data.webs[j])) {
        g.addBidirectionalEdge(data.webs[i].id, data.webs[j].id, 1.0);
      }
    }
  }
  this->originalGraph = g;
  this->workGraph = g;
}

void RegisterAllocator::execute() {
  std::string alg = data.config.algorithm;
  int k = data.config.algorithmParam;
  int n = data.config.numRegisters;

  bool success = false;
  if (alg == "basic") {
    success = runBasicAllocation();
  } /** } else if (alg == "spilling") {
      success = runSpillingAllocation(k);
    } else if (alg == "splitting") {
      success = runSplittingAllocation(k);
    }**/

  // Se falhou, atualiza todas as webs para "M"
  if (!success) {
    for (auto &web : data.webs) {
      web.assignment = "M";
    }
  }
}

void RegisterAllocator::simplifyGraph(int N) {

  // Limpa a stack
  while (!this->simplifyStack.empty()) {
    this->simplifyStack.pop();
  }

  bool nodeRemoved = true;
  while (nodeRemoved) {
    nodeRemoved = false;
    for (Vertex<int> *v : workGraph.getVertexSet()) {
      if (v->getAdj().size() < N) {
        int id = v->getInfo();
        this->simplifyStack.push(id);
        this->workGraph.removeVertex(id);
        nodeRemoved = true;
        break;
      }
    }
  }
}

bool RegisterAllocator::runBasicAllocation() {
  this->workGraph = this->originalGraph;
  int N = data.config.numRegisters;

  simplifyGraph(N);

  // Se sobraram nós no workGraph, todos têm Grau >= N. O Grafo não é
  // N-colorável. O Algoritmo Básico (T2.1) aborta aqui porque não faz
  // Spilling/Splitting.
  if (this->workGraph.getNumVertex() > 0) {
    return false;
  }

  std::unordered_map<int, int> colorMap;

  while (!this->simplifyStack.empty()) {
    int currentId = this->simplifyStack.top();
    this->simplifyStack.pop();

    std::vector<bool> usedColors(N, false);

    Vertex<int> *originalNode = this->originalGraph.findVertex(currentId);

    for (Edge<int> *edge : originalNode->getAdj()) {
      int neighborId = edge->getDest()->getInfo();

      // Se o vizinho já foi colorido, marca a cor dele como usada
      if (colorMap.find(neighborId) != colorMap.end()) {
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

    // Isto nunca deverá acontecer.
    if (assignedColor == -1) {
      return false;
    }

    colorMap[currentId] = assignedColor;
  }

  for (Web &web : data.webs) {
    if (colorMap.find(web.id) != colorMap.end()) {
      web.assignment = "r" + std::to_string(colorMap[web.id]);
    } else {
      // Se por anomalia não tiver cor, atira para memória
      web.assignment = "M";
    }
  }

  return true;
}

bool RegisterAllocator::runSpillingAllocation(int K) {
  int N = data.config.numRegisters;

  for (int spilled = 0; spilled < K; ++spilled) {
    // Restaura workGraph a partir do originalGraph
    this->workGraph = this->originalGraph;
    simplifyGraph(N);

    // Se o grafo ficou vazio, a coloração básica jé é possível
    if (this->workGraph.getNumVertex() == 0) break;

    // Escolher web de maior grau para dar spill para a memória, "M"
    int best = -1, bestDegree = -1;
    for (Vertex<int> *v : workGraph.getVertexSet()) {
      int degree = (int)v->getAdj().size();
      if (degree > bestDegree) {
        bestDegree = degree;
        best = v->getInfo();
      }
    }

    // Passa web para memória, "M", removendo-a do grafo original
    data.webs[best].assignment = "M";
    originalGraph.removeVertex(best);
  }

  return runBasicAllocation();
}

bool RegisterAllocator::runSplittingAllocation(int K) {
  int N = data.config.numRegisters;

  for (int splitAttempt = 0; splitAttempt < K; ++splitAttempt) {
    this->workGraph = this->originalGraph;
    simplifyGraph(N);

    // Se não existem vértices com grau > n - 1, então é possível colorir tudo
    if (this->workGraph.getNumVertex() == 0) {
      return runBasicAllocation();
    }

    int maxDegree = 0;
    for (auto v : workGraph.getVertexSet()) {
      if (v->getAdj().size() > maxDegree)
        maxDegree = v->getAdj().size();
    }

    int maxGlobalGap = 0;
    std::set<int>::const_iterator initMaxGap;
    int nWeb = -1;

    for (auto v : workGraph.getVertexSet()) {
      if (v->getAdj().size() == maxDegree) {
        int maxGap = 0;
        auto currentGap = data.webs[v->getInfo()].longest_dead_interval(maxGap);
        if (maxGap > maxGlobalGap) {
          maxGlobalGap = maxGap;
          initMaxGap = currentGap;
          nWeb = v->getInfo();
        }
      }
    }

    // Esta condição nunca se irá verificar, pois workGraph não está vazio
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
  this->workGraph = this->originalGraph;
  simplifyGraph(N);
  if (this->workGraph.getNumVertex() == 0) {
    return runBasicAllocation();
  }

  return false;
}

bool RegisterAllocator::runHybridAllocation(int N) {
  std::set<int> alreadySplit;
  std::set<int> spilledWebs;

  while (true) {
    this->workGraph = this->originalGraph;

    // Remover do grafo de trabalho os nós que já sofreram Spill direto
    for (int sp : spilledWebs) {
      this->workGraph.removeVertex(sp);
    }

    // 1. Simplificação Padrão (Grau < N)
    simplifyGraph(N);

    // Se o grafo esvaziou, colorir tudo de forma Greedy (Sucesso Imediato)
    if (this->workGraph.getNumVertex() == 0) {
      std::unordered_map<int, int> emptyMap;
      return assignColorsWithPrecolored(N, spilledWebs, emptyMap);
    }

    // 2. Bifurcação de Densidade
    int remainingNodes = this->workGraph.getNumVertex();

    if (remainingNodes <= 20) {
      // Acionar Backtracking (Força Bruta Otimizada)
      std::vector<int> hardNodes;
      for (auto v : this->workGraph.getVertexSet()) {
        hardNodes.push_back(v->getInfo());
      }

      std::unordered_map<int, int> hardColors;
      if (solveBacktracking(hardNodes, 0, N, hardColors)) {
        // Backtracking encontrou a coloração perfeita!
        return assignColorsWithPrecolored(N, spilledWebs, hardColors);
      }
      
      // Se Backtracking falhou, o limite matemático foi atingido.
      // Deixamos o código cair propositadamente para a Heurística de Spill/Split.
    }

    // 3. Mecânica da Heurística (Redução de Pressão)
    int bestNode = -1;
    double minSpillCost = INF;

    // Calcular Spill Cost = (Definições + Usos) / Grau
    for (auto v : this->workGraph.getVertexSet()) {
      int id = v->getInfo();
      Web& w = data.webs[id];
      int degree = v->getAdj().size();
      if (degree == 0) degree = 1; // Proteção contra divisão por 0

      double cost = (double)(w.defs.size() + w.uses.size()) / degree;
      
      if (cost < minSpillCost) {
        minSpillCost = cost;
        bestNode = id;
      }
    }

    // 4. Avaliar viabilidade de Split
    int maxGap = 0;
    auto gapIt = data.webs[bestNode].longest_dead_interval(maxGap);

    // Existe um "dead interval" claro (> 1 de distância) e ainda não foi cortado?
    if (maxGap > 1 && alreadySplit.find(bestNode) == alreadySplit.end()) {
      
      // SIM: Fazer Split 1 vez
      alreadySplit.insert(bestNode);

      int pointL = *gapIt;
      int pointR = *std::next(gapIt);

      Web& w = data.webs[bestNode];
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

      // Reconstruir grafo com a nova web fragmentada e recomeçar o loop
      buildInterferenceGraph(); 
    } else {
      // NÃO (ou já foi split): Spill cirúrgico imediato
      spilledWebs.insert(bestNode);
    }
  }
}

bool RegisterAllocator::solveBacktracking(const std::vector<int>& nodes, int idx, int N, std::unordered_map<int, int>& colors) {
  if (idx == nodes.size()) return true;

  int nodeId = nodes[idx];
  Vertex<int>* v = originalGraph.findVertex(nodeId);

  // Tentar cada cor possível
  for (int c = 0; c < N; c++) {
    bool canColor = true;
    for (Edge<int>* edge : v->getAdj()) {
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

bool RegisterAllocator::assignColorsWithPrecolored(int N, const std::set<int>& spilledWebs, std::unordered_map<int, int> colorMap) {
  
  // Limpar a pilha de simplificação e atribuir cores
  while (!this->simplifyStack.empty()) {
    int currentId = this->simplifyStack.top();
    this->simplifyStack.pop();

    std::vector<bool> usedColors(N, false);
    Vertex<int>* originalNode = this->originalGraph.findVertex(currentId);

    for (Edge<int>* edge : originalNode->getAdj()) {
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

    if (assignedColor == -1) return false; // Falha de segurança, teoric. impossível aqui
    colorMap[currentId] = assignedColor;
  }

  // Escrever atribuição final nas webs globais
  for (Web& web : data.webs) {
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