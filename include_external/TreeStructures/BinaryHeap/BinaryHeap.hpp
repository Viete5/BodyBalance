#ifndef BINARY_HEAP_HPP
#define BINARY_HEAP_HPP

#include <expected>
#include <string>

#include <cstddef>
#include <ostream>
#include <string>
#include "../../Sequence/mutable_array_sequence.h"
#include "../tools/Comparator.hpp"
#include "../tools/TreePrinter.hpp"

template <typename T>
class BinaryHeap {
public:
    using Comparator = int (*)(const T&, const T&);
    using Transform = T (*)(const T&);
    using Predicate = bool (*)(const T&);
    using StringConverter = std::string (*)(const T&);
private:
    mutable_array_sequence<T> items;
    std::size_t size;
    Comparator compare;

    void swap_items(std::size_t first, std::size_t second);
    void sift_up(std::size_t index);
    void sift_down(std::size_t index);

    std::size_t find_index(const T& value) const;
    bool same_nodes(std::size_t index, const BinaryHeap& subtree, std::size_t subtree_index) const;

public:
    BinaryHeap() requires requires(const T& a, const T& b) { a < b; a > b; }
        : BinaryHeap(default_compare<T>) {}
    explicit BinaryHeap(Comparator compare);
    BinaryHeap(T* array, std::size_t count, Comparator compare = default_compare);
    ~BinaryHeap();

    BinaryHeap(const BinaryHeap& other);
    BinaryHeap& operator=(const BinaryHeap& other);
    BinaryHeap(BinaryHeap&& other);
    BinaryHeap& operator=(BinaryHeap&& other);

    std::expected<void, std::string> add(const T& value);
    void remove(const T& value);
    std::expected<T*, std::string> get(const T& value);
    std::expected<const T*, std::string> get(const T& value) const;
    std::expected<BinaryHeap*, std::string> get_subtree(const T& root_value) const;
    std::expected<const T*, std::string> top() const;
    std::expected<T, std::string> extract_top();

    bool contains(const T& value) const;
    bool contains_subtree(const BinaryHeap& subtree) const;

    std::size_t get_size() const;
    bool is_empty() const;
    void clear();
    BinaryHeap* copy() const;
    std::expected<BinaryHeap, std::string> map(Transform transform) const;
    std::expected<BinaryHeap, std::string> where(Predicate predicate) const;
    std::expected<void, std::string> print_structure(std::ostream& out, StringConverter converter, std::size_t max_depth = 3) const;
};

#include "BinaryHeap.tpp"

#endif // BINARY_HEAP_HPP
