#include "Algorithm.h"
#include <algorithm>
#include <stack>
#include <unordered_map>

int basicGraphColoring(InterferenceGraph &interferenceGraph, int N) {
  Graph<int> originalGraph = interferenceGraph.getGraph();
  Graph<int> workGraph = originalGraph; // get a copy of the graph to prevent
                                        // unexpected modifications

  std::unordered_map<int, int> color;
  std::stack<int> stack;
  int maxColorsUsed = 0;

  bool nodeRemoved = true;

  while (nodeRemoved) {
    nodeRemoved = false;
    for (Vertex<int> *v : workGraph.getVertexSet()) {
      if (v->getAdj().size() < N) {
        int id = v->getInfo();
        stack.push(id);
        workGraph.removeVertex(id);
        nodeRemoved = true;
        break;
      }
    }
  }

  while (!stack.empty()) {
    int id = stack.top();
    stack.pop();
    std::vector<bool> used(N, false);
    Vertex<int> *originalVertex = originalGraph.findVertex(id);

    for (Edge<int> *edge : originalVertex->getAdj()) {
      int neighbourId = edge->getDest()->getInfo();
      if (color.count(neighbourId))
        used[color[neighbourId]] = true;
    }

    int c = -1;

    // find the first unused color
    for (int i = 0; i < N; i++) {
      if (!used[i]) {
        c = i;
        break;
      }
    }

    if (c == -1)
      return -1; // should not happen

    // color the initial vertex with the unused color
    color[id] = c;

    // since colors start at 0, add 1
    maxColorsUsed = std::max(maxColorsUsed, c + 1);
  }

  return maxColorsUsed;
}