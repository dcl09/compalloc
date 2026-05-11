#pragma once
#include "../datastructures/Graph.h"
#include "../datastructures/AllocationData.h"
class InterferenceGraph
{
private:
    Graph<int> graph;
public:
    static Graph<int> buildInferenceGraph(const AllocationData &data);
    Graph<int> getGraph() { return graph; };
    void setGraph(Graph<int> newGraph) { graph = newGraph; };
};
