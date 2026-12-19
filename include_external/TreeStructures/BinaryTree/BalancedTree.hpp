#ifndef BALANCED_TREE_HPP
#define BALANCED_TREE_HPP

#include <expected>
#include <string>

#include "BinarySearchTreeBase.hpp"

template <typename T>
class BalancedTree : public BinarySearchTreeBase<T> {
private:
    using Node = typename BinarySearchTreeBase<T>::Node;
    using BinarySearchTreeBase<T>::root;
    using BinarySearchTreeBase<T>::size;
    using BinarySearchTreeBase<T>::compare;
    
    Node* rotate_right(Node*);
    Node* rotate_left(Node*);
    Node* balance(Node*);

    void update_height(Node*);

public:
    using Comparator = typename BinarySearchTreeBase<T>::Comparator;

    BalancedTree();
    BalancedTree(Comparator compare);

    std::expected<void, std::string> add(const T&) override;
    void remove(const T&) override;
    BinarySearchTreeBase<T>* create_empty() const override;
    BinarySearchTreeBase<T>* copy() const override;
};

#include "BalancedTree.tpp"

#endif // BALANCED_TREE_HPP
