#ifndef DIRECTED_GRAPH_HPP
#define DIRECTED_GRAPH_HPP

#include <cstddef>
#include <expected>
#include <string>

#include "Graph.hpp"
#include "../TreeStructures/Dictionary/BinaryTreeDictionaryStorage.hpp"
#include "../TreeStructures/BinaryTree/BalancedTree.hpp"

template <typename V, typename W>
class DirectedGraph : public Graph<V, W> {
public:
    using typename Graph<V, W>::Neighbor;
    using typename Graph<V, W>::NeighborList;
    using typename Graph<V, W>::Storage;

    DirectedGraph();
    DirectedGraph(Storage* storage);

    DirectedGraph(const DirectedGraph& other) = default;
    DirectedGraph& operator=(const DirectedGraph& other) = default;
    DirectedGraph(DirectedGraph&& other) = default;
    DirectedGraph& operator=(DirectedGraph&& other) = default;

    ~DirectedGraph() override = default;

    // Работа с дугами
    bool add_edge(const V& from, const V& to, const W& weight) override;
    bool remove_edge(const V& from, const V& to) override;
    bool set_edge_weight(const V& from, const V& to, const W& weight) override;

    bool is_directed() const override;

    // Степени и соседи
    std::expected<std::size_t, std::string> get_in_degree(const V& vertex) const;
    std::expected<std::size_t, std::string> get_out_degree(const V& vertex) const;

    // Анализ графа
    bool has_cycle() const override;
    std::expected<mutable_array_sequence<V>, std::string> topological_sort() const;

    // Построение порождённого подграфа
    DirectedGraph<V, W>* get_subgraph(const mutable_array_sequence<V>& vertices) const override;
};

#include "DirectedGraph.tpp"

#endif // DIRECTED_GRAPH_HPP
