#include "BinarySearchTree.hpp"

#include <memory>

template <typename T>
BinarySearchTree<T>::BinarySearchTree()
    : BinarySearchTreeBase<T>() {}

template <typename T>
BinarySearchTree<T>::BinarySearchTree(
    Comparator compare)
    : BinarySearchTreeBase<T>(compare) {}

template <typename T>
std::expected<void, std::string> BinarySearchTree<T>::add(const T& new_value) {
    if (!compare) return std::unexpected("Не задана функция сравнения");
    Node** current = &root;

    while (*current) {
        int result = compare(new_value, (*current)->data);

        if (result < 0) current = &(*current)->left;
        else if (result > 0) current = &(*current)->right;
        else return std::unexpected("Значение уже существует");
    }

    *current = new Node(new_value);
    ++size;
    return {};
}

template <typename T>
void BinarySearchTree<T>::remove(const T& value) {
    if (!compare) return;
    Node** node_ptr = &root;

    while (*node_ptr) {
        int result = compare(value, (*node_ptr)->data);
        if (result == 0) break;

        if (result < 0) node_ptr = &(*node_ptr)->left;
        else node_ptr = &(*node_ptr)->right;
    }

    if (!*node_ptr) return;

    Node* removed = *node_ptr;

    if (!removed->left) {
        *node_ptr = removed->right;
    }
    else if (!removed->right) {
        *node_ptr = removed->left;
    }
    else {
        Node** replacement_ptr = &removed->right;

        while ((*replacement_ptr)->left) {
            replacement_ptr = &(*replacement_ptr)->left;
        }

        Node* replacement = *replacement_ptr;
        *replacement_ptr = replacement->right;

        replacement->left = removed->left;
        replacement->right = removed->right;
        *node_ptr = replacement;
    }

    delete removed;
    --size;
}

template <typename T>
BinarySearchTreeBase<T>* BinarySearchTree<T>::create_empty() const{
    return new BinarySearchTree<T>(compare);
}

template <typename T>
BinarySearchTreeBase<T>* BinarySearchTree<T>::copy() const{
    return new BinarySearchTree<T>(*this);
}