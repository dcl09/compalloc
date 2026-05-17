#pragma once
#include "../datastructures/AllocationData.h"
#include "../datastructures/Graph.h"
#include <stack>

class RegisterAllocator {
private:
  AllocationData &data;
  Graph<int> originalGraph;
  Graph<int> workGraph; // copy of the originalGraph to prevent unexpected
                        // modifications
  std::stack<int> simplifyStack;

  // Métodos internos de gestão do grafo
  void buildInterferenceGraph();
  void simplifyGraph(int N);

  // Algoritmos internos
  bool runBasicAllocation();
  /*bool runSpillingAllocation(int K);
  bool runSplittingAllocation(int K);*/

public:
  explicit RegisterAllocator(AllocationData &parsedData);

  void execute();
};