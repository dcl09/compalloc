#include "Basic.h"
#include <stack>
#include <unordered_map>

int basicGraphColoring(InterferenceGraph InterferenceGraph, int N) {
    Graph<int> graph = InterferenceGraph.getGraph(); // get a copy of the graph to prevent unexpected modifications
    std::unordered_map<int, int> color;
    std::stack<Vertex<int>> stack;
    int colorsUsed = 0;

    // no need for exterior loop because we don't allow spilling here
    for (Vertex<int>* vertex: graph.getVertexSet()) {
        if (vertex->getIndegree() < N) {
            graph.removeVertex(vertex->getInfo());
            stack.push(*vertex);
        }
    }

    while (!stack.empty()) {
        Vertex<int> vertex = stack.top(); stack.pop();
        std::vector<bool> used(N,false);

        for (Edge<int>* edge: vertex.getAdj()) {
            Vertex<int>* neighbour = edge->getDest();
            if (color.count(neighbour->getNum())) 
              used[color[neighbour->getNum()]] = true;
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
        
        // only assign after -1 guard to prevent dirty state
        colorsUsed = c;  

        // color the initial vertex with the unused color
        color[vertex.getNum()] = c;
    }

    return colorsUsed; // should work to return the amount of colors used to color the graph?
}