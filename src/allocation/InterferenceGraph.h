#pragma once
#include "../datastructures/Graph.h"
#include "../datastructures/AllocationData.h"
class InterferenceGraph
{
public:
    static Graph<int> buildInferenceGraph(const AllocationData &data);
};
