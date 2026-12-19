#ifndef BINARY_SEARCH_TREE_HPP
#define BINARY_SEARCH_TREE_HPP

#include <expected>
#include <string>

#include "BinarySearchTreeBase.hpp"

template <typename T>
class BinarySearchTree : public BinarySearchTreeBase<T> {
private:
    using Node = typename BinarySearchTreeBase<T>::Node;
    using BinarySearchTreeBase<T>::root;
    using BinarySearchTreeBase<T>::size;
    using BinarySearchTreeBase<T>::compare;

public:
    using Comparator = typename BinarySearchTreeBase<T>::Comparator;

    BinarySearchTree();
    BinarySearchTree(Comparator compare);

    std::expected<void, std::string> add(const T& data) override;
    void remove(const T& data) override;
    BinarySearchTreeBase<T>* create_empty() const override;
    BinarySearchTreeBase<T>* copy() const override;
};

#include "BinarySearchTree.tpp"

#endif // BINARY_SEARCH_TREE_HPP
