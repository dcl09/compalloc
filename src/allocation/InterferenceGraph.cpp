#include "InterferenceGraph.h"

Graph<int> InterferenceGraph::buildInferenceGraph(const AllocationData &data)
{
    Graph<int> g;
    // Cada nó do grafo é identificado pelo id da Web.
    for (auto w : data.webs)
    {
        g.addVertex(w.id);
    }
    // Iteramos por todos as webs e criamos arestas, se 2 webs estão ativas no mesmo momento
    for (int i = 0; i < data.webs.size(); i++)
    {
        for (int j = i + 1; j < data.webs.size(); j++)
        {
            if (data.webs[i].interferesWidth(data.webs[j]))
            {
                g.addBidirectionalEdge(data.webs[i].id, data.webs[j].id, 1.0);
            }
        }
    }
    return g;
}