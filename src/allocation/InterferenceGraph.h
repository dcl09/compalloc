#include "../datastructures/Graph.h"
#include "../datastructures/AllocationData.h"
class InterferenceGraph
{
public:
    static Graph<std::string> buildInferenceGraph(const AllocationData &data);
};
