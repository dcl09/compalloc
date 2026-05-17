#include "RegisterAllocator.h"

RegisterAllocator::RegisterAllocator(AllocationData &parsedData)
    : data(parsedData) {
  buildInterferenceGraph();
}

void RegisterAllocator::buildInterferenceGraph() {
  std::vector<int> ids;
  for (auto v : originalGraph.getVertexSet())
    ids.push_back(v->getInfo());
  for (int id : ids)
    originalGraph.removeVertex(id);

  for (auto &w : data.webs)
    originalGraph.addVertex(w.id);

  for (int i = 0; i < (int)data.webs.size(); i++)
    for (int j = i + 1; j < (int)data.webs.size(); j++)
      if (data.webs[i].interferesWidth(data.webs[j]))
        originalGraph.addBidirectionalEdge(data.webs[i].id, data.webs[j].id,
                                           1.0);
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
  } else if (alg == "free") {
    success = runHybridAllocation(n);
  }

  if (!success) {
    for (auto &web : data.webs) {
      if (web.assignment != "M" && web.assignment.empty()) {
        web.assignment = "M";
      }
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

int RegisterAllocator::countActiveNodes() {
  int activeCount = 0;
  for (auto v : originalGraph.getVertexSet()) {
    if (v->isActive())
      activeCount++;
  }
  return activeCount;
}

void RegisterAllocator::resetGraphState(const std::set<int> &spilledWebs) {
  for (auto v : originalGraph.getVertexSet()) {
    bool isSpilled = (spilledWebs.find(v->getInfo()) != spilledWebs.end());
    v->setActive(!isSpilled);
  }
}

bool RegisterAllocator::assignColors(int N, const std::set<int> &spilledWebs,
                                     std::unordered_map<int, int> colorMap) {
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
        if (neighborColor < N)
          usedColors[neighborColor] = true;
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
      return false;
    colorMap[currentId] = assignedColor;
  }

  for (Web &web : data.webs) {
    if (spilledWebs.count(web.id)) {
      web.assignment = "M";
    } else if (colorMap.find(web.id) != colorMap.end()) {
      web.assignment = "r" + std::to_string(colorMap[web.id]);
    } else {
      web.assignment = "M";
    }
  }
  return true;
}

bool RegisterAllocator::performSplit(int webId,
                                     std::set<int>::const_iterator gapIt) {
  if (gapIt == data.webs[webId].lines.end() ||
      std::next(gapIt) == data.webs[webId].lines.end())
    return false;

  data.webs.reserve(data.webs.size() + 1);

  Web &w = data.webs[webId];
  int pointL = *gapIt;
  int pointR = *std::next(gapIt);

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
  buildInterferenceGraph();
  return true;
}

bool RegisterAllocator::runBasicAllocation() {
  int N = data.config.numRegisters;
  resetGraphState();
  simplifyGraph(N, true);

  if (countActiveNodes() > 0)
    return false;
  return assignColors(N);
}

bool RegisterAllocator::runSpillingAllocation(int K) {
  int N = data.config.numRegisters;
  std::set<int> spilledWebs;

  resetGraphState();
  simplifyGraph(N, true);

  for (int spilled = 0; spilled < K; ++spilled) {
    if (countActiveNodes() == 0)
      break;

    int bestNode = -1;
    double minSpillCost = INF;

    for (auto v : originalGraph.getVertexSet()) {
      if (!v->isActive())
        continue;

      int id = v->getInfo();
      Web &w = data.webs[id];
      int degree = getActiveDegree(v);
      if (degree == 0)
        degree = 1;

      double cost = (double)(w.defs.size() + w.uses.size()) / degree;
      if (cost < minSpillCost) {
        minSpillCost = cost;
        bestNode = id;
      }
    }

    if (bestNode != -1) {
      spilledWebs.insert(bestNode);
      originalGraph.findVertex(bestNode)->setActive(false);
      simplifyGraph(N, false);
    }
  }

  if (countActiveNodes() > 0)
    return false;

  return assignColors(N, spilledWebs);
}

bool RegisterAllocator::runSplittingAllocation(int K) {
  int N = data.config.numRegisters;

  for (int splitAttempt = 0; splitAttempt < K; ++splitAttempt) {
    resetGraphState();
    simplifyGraph(N, true);

    if (countActiveNodes() == 0)
      return assignColors(N);

    int maxGap;
    std::set<int>::const_iterator gapIt;
    int bestNode = getHighestDegreeNode(true, maxGap, gapIt);

    if (bestNode == -1 || maxGap <= 1)
      break;

    performSplit(bestNode, gapIt);
  }

  resetGraphState();
  simplifyGraph(N, true);

  if (countActiveNodes() == 0)
    return assignColors(N);
  return false;
}

bool RegisterAllocator::runHybridAllocation(int N) {
  std::set<int> alreadySplit;
  std::set<int> spilledWebs;

  while (true) {
    resetGraphState(spilledWebs);
    simplifyGraph(N, true);

    int remainingNodes = countActiveNodes();
    if (remainingNodes == 0)
      return assignColors(N, spilledWebs);

    if (remainingNodes <= 20) {
      std::vector<int> hardNodes;
      for (auto v : originalGraph.getVertexSet()) {
        if (v->isActive())
          hardNodes.push_back(v->getInfo());
      }

      std::unordered_map<int, int> hardColors;
      if (solveBacktracking(hardNodes, 0, N, hardColors)) {
        return assignColors(N, spilledWebs, hardColors);
      }
    }

    int bestNode = -1;
    double minSpillCost = INF;

    for (auto v : originalGraph.getVertexSet()) {
      if (!v->isActive())
        continue;

      int id = v->getInfo();
      Web &w = data.webs[id];
      int degree = getActiveDegree(v);
      if (degree == 0)
        degree = 1;

      double cost = (double)(w.defs.size() + w.uses.size()) / degree;
      if (cost < minSpillCost) {
        minSpillCost = cost;
        bestNode = id;
      }
    }

    if (bestNode == -1) {
      return false;
    }

    int maxGap = 0;
    auto gapIt = data.webs[bestNode].longest_dead_interval(maxGap);

    if (maxGap > 1 && alreadySplit.find(bestNode) == alreadySplit.end()) {
      alreadySplit.insert(bestNode);
      performSplit(bestNode, gapIt);
    } else {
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
      colors.erase(nodeId);
    }
  }
  return false;
}

void RegisterAllocator::simplifyGraph(int N, bool clearStack) {
  if (clearStack) {
    while (!this->simplifyStack.empty()) {
      this->simplifyStack.pop();
    }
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

int RegisterAllocator::getHighestDegreeNode(
    bool useGapTiebreaker, int &maxGapOut,
    std::set<int>::const_iterator &gapItOut) {
  int maxDegree = -1;
  maxGapOut = 0;
  int bestNode = -1;

  for (auto v : originalGraph.getVertexSet()) {
    if (v->isActive()) {
      int degree = getActiveDegree(v);
      if (degree >= maxDegree) {
        int maxGap = 0;
        auto currentGap = data.webs[v->getInfo()].longest_dead_interval(maxGap);

        if (degree > maxDegree ||
            (useGapTiebreaker && degree == maxDegree && maxGap > maxGapOut)) {
          maxDegree = degree;
          maxGapOut = maxGap;
          gapItOut = currentGap;
          bestNode = v->getInfo();
        }
      }
    }
  }
  return bestNode;
}
