#ifndef DIRECTED_GRAPH_TPP
#define DIRECTED_GRAPH_TPP

#include "DirectedGraph.hpp"

#include <expected>
#include <memory>
#include <string>

template <typename V, typename W>
DirectedGraph<V, W>::DirectedGraph()
    : Graph<V, W>(new BinaryTreeDictionaryStorage<V, NeighborList>(
          new BalancedTree<DictionaryPair<V, NeighborList>>())) {}

template <typename V, typename W>
DirectedGraph<V, W>::DirectedGraph(Storage* storage)
    : Graph<V, W>(storage) {}

template <typename V, typename W>
bool DirectedGraph<V, W>::add_edge(const V& from, const V& to, const W& weight) {
    if (!this->contains_vertex(from) || !this->contains_vertex(to)) return false;
    if (this->contains_edge(from, to)) return false;

    Neighbor neighbor{to, weight};
    auto entry = this->adjacency.get(from);
    if (!entry) return false;
    (*entry)->append(neighbor);
    this->edge_count++;
    return true;
}

template <typename V, typename W>
bool DirectedGraph<V, W>::remove_edge(const V& from, const V& to) {
    if (!this->contains_vertex(from) || !this->contains_vertex(to)) return false;

    auto entry = this->adjacency.get(from);
    if (!entry) return false;
    NeighborList& neighbors = **entry;
    NeighborList new_neighbors;
    bool found = false;

    for (int i = 0; i < neighbors.get_length(); ++i) {
        if (!found && neighbors.at_unchecked(i).vertex == to) {
            found = true;
            continue;
        }
        new_neighbors.append(neighbors.at_unchecked(i));
    }

    if (!found) return false;

    neighbors = new_neighbors;
    this->edge_count--;
    return true;
}

template <typename V, typename W>
bool DirectedGraph<V, W>::set_edge_weight(const V& from, const V& to, const W& weight) {
    if (!this->contains_vertex(from) || !this->contains_vertex(to)) return false;

    auto entry = this->adjacency.get(from);
    if (!entry) return false;
    NeighborList& neighbors = **entry;
    for (int i = 0; i < neighbors.get_length(); ++i) {
        if (neighbors.at_unchecked(i).vertex == to) {
            neighbors.at_unchecked(i).weight = weight;
            return true;
        }
    }
    return false;
}

template <typename V, typename W>
bool DirectedGraph<V, W>::is_directed() const {
    return true;
}

template <typename V, typename W>
std::expected<std::size_t, std::string> DirectedGraph<V, W>::get_in_degree(const V& vertex) const {
    if (!this->contains_vertex(vertex)) {
        return std::unexpected("Вершина не найдена в графе");
    }
    std::size_t count = 0;
    const mutable_array_sequence<V>& vertices = this->get_vertices();
    for (int i = 0; i < vertices.get_length(); ++i) {
        auto entry = this->adjacency.get(vertices.at_unchecked(i));
        if (!entry) return std::unexpected(entry.error());
        const NeighborList& neighbors = **entry;
        for (int j = 0; j < neighbors.get_length(); ++j) {
            if (neighbors.at_unchecked(j).vertex == vertex) {
                count++;
            }
        }
    }
    return count;
}

template <typename V, typename W>
std::expected<std::size_t, std::string> DirectedGraph<V, W>::get_out_degree(const V& vertex) const {
    if (!this->contains_vertex(vertex)) {
        return std::unexpected("Вершина не найдена в графе");
    }
    auto entry = this->adjacency.get(vertex);
    if (!entry) return std::unexpected(entry.error());
    return static_cast<std::size_t>((*entry)->get_length());
}

template <typename V, typename W>
bool DirectedGraph<V, W>::has_cycle() const {
    struct Frame {
        V vertex;
        int next_neighbor;
    };

    // Цвета: 0 = белый (не посещён), 1 = серый (в текущем пути стека), 2 = чёрный (полностью обработан)
    Dictionary<V, int> color(
        new BinaryTreeDictionaryStorage<V, int>(
            new BalancedTree<DictionaryPair<V, int>>()));

    const mutable_array_sequence<V>& vertices = this->get_vertices();
    for (int i = 0; i < vertices.get_length(); ++i) {
        color.add(vertices.at_unchecked(i), 0);
    }

    mutable_array_sequence<Frame> stack;

    for (int i = 0; i < vertices.get_length(); ++i) {
        const V& start_vertex = vertices.at_unchecked(i);
        auto start_color = color.get(start_vertex);
        if (!start_color) return false;
        if (**start_color != 0) {
            continue;
        }

        **start_color = 1;
        stack.append(Frame{start_vertex, 0});

        while (stack.get_length() > 0) {
            int top_idx = stack.get_length() - 1;
            V u = stack.at_unchecked(top_idx).vertex;
            int next_idx = stack.at_unchecked(top_idx).next_neighbor;
            auto entry = this->adjacency.get(u);
            if (!entry) return false;
            const NeighborList& neighbors = **entry;

            if (next_idx < neighbors.get_length()) {
                stack.at_unchecked(top_idx).next_neighbor++;
                const V next_vertex = neighbors.at_unchecked(next_idx).vertex;
                auto next_color_entry = color.get(next_vertex);
                if (!next_color_entry) return false;
                int next_color = **next_color_entry;

                if (next_color == 1) {
                    return true; // Обратное ребро к вершине на стеке -> обнаружен цикл
                }
                if (next_color == 0) {
                    **next_color_entry = 1;
                    stack.append(Frame{next_vertex, 0});
                }
            } else {
                auto u_color = color.get(u);
                if (!u_color) return false;
                **u_color = 2; // Все исходящие рёбра исследованы
                stack.pop();
            }
        }
    }

    return false;
}

template <typename V, typename W>
std::expected<mutable_array_sequence<V>, std::string> DirectedGraph<V, W>::topological_sort() const {
    if (this->has_cycle()) {
        return std::unexpected("Граф содержит цикл, топологическая сортировка невозможна");
    }

    Dictionary<V, bool> visited(
        new BinaryTreeDictionaryStorage<V, bool>(
            new BalancedTree<DictionaryPair<V, bool>>()));

    mutable_array_sequence<V> post_order;
    const mutable_array_sequence<V>& vertices = this->get_vertices();

    struct Frame {
        V vertex;
        int next_neighbor;
    };

    mutable_array_sequence<Frame> stack;

    for (int i = 0; i < vertices.get_length(); ++i) {
        const V& root = vertices.at_unchecked(i);
        if (visited.contains_key(root)) {
            continue;
        }

        visited.add(root, true);
        stack.append(Frame{root, 0});

        while (stack.get_length() > 0) {
            int top_idx = stack.get_length() - 1;
            V u = stack.at_unchecked(top_idx).vertex;
            int next_idx = stack.at_unchecked(top_idx).next_neighbor;
            auto entry = this->adjacency.get(u);
            if (!entry) return std::unexpected(entry.error());
            const NeighborList& neighbors = **entry;

            if (next_idx < neighbors.get_length()) {
                stack.at_unchecked(top_idx).next_neighbor++;
                const V& next_vertex = neighbors.at_unchecked(next_idx).vertex;
                if (!visited.contains_key(next_vertex)) {
                    visited.add(next_vertex, true);
                    stack.append(Frame{next_vertex, 0});
                }
            } else {
                post_order.append(u);
                stack.pop();
            }
        }
    }

    mutable_array_sequence<V> result;
    for (int i = post_order.get_length() - 1; i >= 0; --i) {
        result.append(post_order.at_unchecked(i));
    }

    return result;
}

template <typename V, typename W>
DirectedGraph<V, W>* DirectedGraph<V, W>::get_subgraph(const mutable_array_sequence<V>& vertices) const {
    auto sub = std::make_unique<DirectedGraph<V, W>>();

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
            if (in_sub.contains_key(v)) {
                sub->add_edge(u, v, neighbors.at_unchecked(j).weight);
            }
        }
    }

    return sub.release();
}

#endif // DIRECTED_GRAPH_TPP
