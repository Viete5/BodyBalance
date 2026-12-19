#include "BinaryTreeStorage.hpp"

#include <memory>

template <typename T>
BinaryTreeStorage<T>::BinaryTreeStorage(BinarySearchTreeBase<T>* tree)
    : tree(tree) {
}

template <typename T>
BinaryTreeStorage<T>::~BinaryTreeStorage() {
    delete tree;
}

template <typename T>
BinaryTreeStorage<T>::BinaryTreeStorage(const BinaryTreeStorage& other)
    : tree(other.tree ? other.tree->copy() : nullptr) {}

template <typename T>
BinaryTreeStorage<T>& BinaryTreeStorage<T>::operator=(const BinaryTreeStorage& other) {
    if (this == &other) return *this;

    BinarySearchTreeBase<T>* new_tree = other.tree ? other.tree->copy() : nullptr;
    delete tree;
    tree = new_tree;

    return *this;
}

template <typename T>
BinaryTreeStorage<T>::BinaryTreeStorage(BinaryTreeStorage&& other) noexcept
    : tree(other.tree) {
    other.tree = nullptr;
}

template <typename T>
BinaryTreeStorage<T>& BinaryTreeStorage<T>::operator=(BinaryTreeStorage&& other) noexcept {
    if (this == &other) return *this;

    delete tree;
    tree = other.tree;
    other.tree = nullptr;

    return *this;
}

template <typename T>
std::expected<void, std::string> BinaryTreeStorage<T>::add(const T& value) {
    if (!tree) return std::unexpected("Дерево не задано");
    return tree->add(value);
}

template <typename T>
std::expected<const T*, std::string> BinaryTreeStorage<T>::top() const {
    if (is_empty()) return std::unexpected("Хранилище пусто");
    return tree->top();
}

template <typename T>
std::expected<T, std::string> BinaryTreeStorage<T>::extract_top() {
    if (is_empty()) return std::unexpected("Хранилище пусто");
    return tree->extract_top();
}

template <typename T>
bool BinaryTreeStorage<T>::contains(const T& value) const {
    return tree && tree->contains(value);
}

template <typename T>
bool BinaryTreeStorage<T>::is_empty() const {
    return !tree || tree->is_empty();
}

template <typename T>
std::size_t BinaryTreeStorage<T>::get_size() const {
    return tree ? tree->get_size() : 0;
}

template <typename T>
void BinaryTreeStorage<T>::clear() {
    if (tree) tree->clear();
}

template <typename T>
BinaryTreeStorage<T>* BinaryTreeStorage<T>::copy() const {
    return new BinaryTreeStorage<T>(*this);
}

template <typename T>
std::expected<IPriorityQueueStorage<T>*, std::string> BinaryTreeStorage<T>::map(Transform transform) const {
    if (!tree) return std::unexpected("Дерево не задано");

    auto result = tree->map(transform);
    if (!result) return std::unexpected(result.error());
    std::unique_ptr<BinarySearchTreeBase<T>> owner(*result);
    auto* storage = new BinaryTreeStorage<T>(owner.get());
    owner.release();
    return storage;
}

template <typename T>
std::expected<IPriorityQueueStorage<T>*, std::string> BinaryTreeStorage<T>::where(Predicate predicate) const {
    if (!predicate) return std::unexpected("Не задано условие отбора");
    if (!tree) return std::unexpected("Дерево не задано");

    auto result = tree->where(predicate);
    if (!result) return std::unexpected(result.error());
    std::unique_ptr<BinarySearchTreeBase<T>> owner(*result);
    auto* storage = new BinaryTreeStorage<T>(owner.get());
    owner.release();
    return storage;
}
