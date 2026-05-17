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
    /** } else if (alg == "spilling") {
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
