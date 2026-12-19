#ifndef UNDIRECTED_GRAPH_TPP
#define UNDIRECTED_GRAPH_TPP

#include "UndirectedGraph.hpp"

#include <expected>
#include <memory>
#include <string>

template <typename V, typename W>
UndirectedGraph<V, W>::UndirectedGraph()
    : Graph<V, W>(new BinaryTreeDictionaryStorage<V, NeighborList>(
          new BalancedTree<DictionaryPair<V, NeighborList>>())) {}

template <typename V, typename W>
UndirectedGraph<V, W>::UndirectedGraph(Storage* storage)
    : Graph<V, W>(storage) {}

template <typename V, typename W>
bool UndirectedGraph<V, W>::add_edge(const V& from, const V& to, const W& weight) {
    if (!this->contains_vertex(from) || !this->contains_vertex(to)) return false;
    if (this->contains_edge(from, to)) return false;

    Neighbor neighbor_to{to, weight};
    auto entry = this->adjacency.get(from);
    if (!entry) return false;
    if (from == to) {
        (*entry)->append(neighbor_to);
    } else {
        auto reverse = this->adjacency.get(to);
        if (!reverse) return false;
        NeighborList updated_from(**entry);
        updated_from.append(neighbor_to);
        (*reverse)->append({from, weight});
        **entry = std::move(updated_from);
    }

    this->edge_count++;
    return true;
}

template <typename V, typename W>
bool UndirectedGraph<V, W>::remove_edge(const V& from, const V& to) {
    if (!this->contains_vertex(from) || !this->contains_vertex(to)) return false;
    if (!this->contains_edge(from, to)) return false;

    auto entry = this->adjacency.get(from);
    if (!entry) return false;
    NeighborList& from_neighbors = **entry;
    NeighborList new_from_neighbors;
    bool found_from = false;
    for (int i = 0; i < from_neighbors.get_length(); ++i) {
        if (!found_from && from_neighbors.at_unchecked(i).vertex == to) {
            found_from = true;
            continue;
        }
        new_from_neighbors.append(from_neighbors.at_unchecked(i));
    }
    from_neighbors = new_from_neighbors;

    if (!(from == to)) {
        auto entry = this->adjacency.get(to);
        if (!entry) return false;
        NeighborList& to_neighbors = **entry;
        NeighborList new_to_neighbors;
        bool found_to = false;
        for (int i = 0; i < to_neighbors.get_length(); ++i) {
            if (!found_to && to_neighbors.at_unchecked(i).vertex == from) {
                found_to = true;
                continue;
            }
            new_to_neighbors.append(to_neighbors.at_unchecked(i));
        }
        to_neighbors = new_to_neighbors;
    }

    this->edge_count--;
    return true;
}

template <typename V, typename W>
bool UndirectedGraph<V, W>::set_edge_weight(const V& from, const V& to, const W& weight) {
    if (!this->contains_vertex(from) || !this->contains_vertex(to)) return false;
    if (!this->contains_edge(from, to)) return false;

    auto entry = this->adjacency.get(from);
    if (!entry) return false;
    NeighborList& from_neighbors = **entry;
    for (int i = 0; i < from_neighbors.get_length(); ++i) {
        if (from_neighbors.at_unchecked(i).vertex == to) {
            from_neighbors.at_unchecked(i).weight = weight;
            break;
        }
    }

    if (!(from == to)) {
        auto entry = this->adjacency.get(to);
        if (!entry) return false;
        NeighborList& to_neighbors = **entry;
        for (int i = 0; i < to_neighbors.get_length(); ++i) {
            if (to_neighbors.at_unchecked(i).vertex == from) {
                to_neighbors.at_unchecked(i).weight = weight;
                break;
            }
        }
    }

    return true;
}

template <typename V, typename W>
bool UndirectedGraph<V, W>::is_directed() const {
    return false;
}

template <typename V, typename W>
std::expected<std::size_t, std::string> UndirectedGraph<V, W>::get_degree(const V& vertex) const {
    if (!this->contains_vertex(vertex)) {
        return std::unexpected("Вершина не найдена в графе");
    }
    auto entry = this->adjacency.get(vertex);
    if (!entry) return std::unexpected(entry.error());
    return static_cast<std::size_t>((*entry)->get_length());
}

template <typename V, typename W>
bool UndirectedGraph<V, W>::has_cycle() const {
    Dictionary<V, bool> visited(
        new BinaryTreeDictionaryStorage<V, bool>(
            new BalancedTree<DictionaryPair<V, bool>>()));
    Dictionary<V, V> parent(
        new BinaryTreeDictionaryStorage<V, V>(
            new BalancedTree<DictionaryPair<V, V>>()));

    const mutable_array_sequence<V>& vertices = this->get_vertices();

    for (int i = 0; i < vertices.get_length(); ++i) {
        const V& root = vertices.at_unchecked(i);
        if (visited.contains_key(root)) {
            continue;
        }

        mutable_array_sequence<V> queue;
        visited.add(root, true);
        queue.append(root);

        int head = 0;
        while (head < queue.get_length()) {
            V u = queue.at_unchecked(head++);
            auto entry = this->adjacency.get(u);
            if (!entry) return false;
            const NeighborList& neighbors = **entry;
            for (int j = 0; j < neighbors.get_length(); ++j) {
                const V& v = neighbors.at_unchecked(j).vertex;
                if (v == u) {
                    return true; // Петля
                }
                if (!visited.contains_key(v)) {
                    visited.add(v, true);
                    parent.add(v, u);
                    queue.append(v);
                } else {
                    // Вершина v уже посещена. Если это не родитель вершины u, значит есть цикл.
                    auto previous = parent.get(u);
                    if (!previous || !(**previous == v)) {
                        return true;
                    }
                }
            }
        }
    }

    return false;
}

template <typename V, typename W>
bool UndirectedGraph<V, W>::is_connected() const {
    if (this->get_vertex_count() <= 1) return true;
    const mutable_array_sequence<V>& vertices = this->get_vertices();
    std::expected<mutable_array_sequence<V>, std::string> dfs_res = this->dfs(vertices.at_unchecked(0));
    if (!dfs_res) return false;
    return dfs_res->get_length() == static_cast<int>(this->get_vertex_count());
}

template <typename V, typename W>
bool UndirectedGraph<V, W>::is_tree() const {
    if (this->is_empty()) return true;
    return is_connected() && !has_cycle();
}

template <typename V, typename W>
UndirectedGraph<V, W>* UndirectedGraph<V, W>::get_subgraph(const mutable_array_sequence<V>& vertices) const {
    auto sub = std::make_unique<UndirectedGraph<V, W>>();

    Dictionary<V, bool> in_sub(
        new BinaryTreeDictionaryStorage<V, bool>(
            new BalancedTree<DictionaryPair<V, bool>>()));

    for (int i = 0; i < vertices.get_length(); ++i) {
        const V& v = vertices.at_unchecked(i);
        if (this->contains_vertex(v) && !in_sub.contains_key(v)) {
            in_sub.add(v, true);
            sub->add_vertex(v);
        }
    }

    const mutable_array_sequence<V>& sub_vertices = sub->get_vertices();
    for (int i = 0; i < sub_vertices.get_length(); ++i) {
        const V& u = sub_vertices.at_unchecked(i);
        auto entry = this->adjacency.get(u);
        if (!entry) return nullptr;
        const NeighborList& neighbors = **entry;
        for (int j = 0; j < neighbors.get_length(); ++j) {
            const V& v = neighbors.at_unchecked(j).vertex;
            if (in_sub.contains_key(v) && !sub->contains_edge(u, v)) {
                sub->add_edge(u, v, neighbors.at_unchecked(j).weight);
            }
        }
    }

    return sub.release();
}

#endif // UNDIRECTED_GRAPH_TPP
