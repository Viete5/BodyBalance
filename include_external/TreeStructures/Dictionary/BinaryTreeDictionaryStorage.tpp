#include "BinaryTreeDictionaryStorage.hpp"

#include <memory>

template <typename Key, typename Value>
BinaryTreeDictionaryStorage<Key, Value>::BinaryTreeDictionaryStorage(
    BinarySearchTreeBase<Pair>* tree, Comparator compare)
    : compare(compare), tree(tree) {
}

template <typename Key, typename Value>
BinaryTreeDictionaryStorage<Key, Value>::~BinaryTreeDictionaryStorage() {
    delete tree;
}

template <typename Key, typename Value>
BinaryTreeDictionaryStorage<Key, Value>::BinaryTreeDictionaryStorage(const BinaryTreeDictionaryStorage& other)
    : compare(other.compare), tree(other.tree ? other.tree->copy() : nullptr) {}

template <typename Key, typename Value>
BinaryTreeDictionaryStorage<Key, Value>&
BinaryTreeDictionaryStorage<Key, Value>::operator=(const BinaryTreeDictionaryStorage& other) {
    if (this == &other) return *this;

    BinarySearchTreeBase<Pair>* new_tree = other.tree ? other.tree->copy() : nullptr;
    delete tree;
    tree = new_tree;
    compare = other.compare;

    return *this;
}

template <typename Key, typename Value>
BinaryTreeDictionaryStorage<Key, Value>::BinaryTreeDictionaryStorage(BinaryTreeDictionaryStorage&& other) noexcept
    : compare(other.compare), tree(other.tree) {
    other.tree = nullptr;
}

template <typename Key, typename Value>
BinaryTreeDictionaryStorage<Key, Value>&
BinaryTreeDictionaryStorage<Key, Value>::operator=(BinaryTreeDictionaryStorage&& other) noexcept {
    if (this == &other) return *this;

    delete tree;
    tree = other.tree;
    compare = other.compare;
    other.tree = nullptr;

    return *this;
}

template <typename Key, typename Value>
std::expected<void, std::string> BinaryTreeDictionaryStorage<Key, Value>::add(const Key& key, const Value& value) {
    if (!tree || !compare) return std::unexpected("Не задано дерево или функция сравнения");
    return tree->add(Pair(key, value, compare));
}

template <typename Key, typename Value>
void BinaryTreeDictionaryStorage<Key, Value>::remove(const Key& key) {
    if (tree && compare) tree->remove(Pair(key, compare));
}

template <typename Key, typename Value>
std::expected<Value*, std::string> BinaryTreeDictionaryStorage<Key, Value>::get(const Key& key) {
    if (!tree || !compare) return std::unexpected("Не задано дерево или функция сравнения");
    auto pair = tree->get(Pair(key, compare));
    if (!pair) return std::unexpected(pair.error());
    return &(*pair)->value;
}

template <typename Key, typename Value>
std::expected<const Value*, std::string> BinaryTreeDictionaryStorage<Key, Value>::get(const Key& key) const {
    if (!tree || !compare) return std::unexpected("Не задано дерево или функция сравнения");
    const BinarySearchTreeBase<Pair>* const_tree = tree;
    auto pair = const_tree->get(Pair(key, compare));
    if (!pair) return std::unexpected(pair.error());
    return &(*pair)->value;
}

template <typename Key, typename Value>
bool BinaryTreeDictionaryStorage<Key, Value>::contains_key(const Key& key) const {
    return tree && compare && tree->contains(Pair(key, compare));
}

template <typename Key, typename Value>
std::size_t BinaryTreeDictionaryStorage<Key, Value>::get_size() const {
    return tree ? tree->get_size() : 0;
}

template <typename Key, typename Value>
bool BinaryTreeDictionaryStorage<Key, Value>::is_empty() const {
    return !tree || tree->is_empty();
}

template <typename Key, typename Value>
void BinaryTreeDictionaryStorage<Key, Value>::clear() {
    if (tree) tree->clear();
}

template <typename Key, typename Value>
std::expected<void, std::string> BinaryTreeDictionaryStorage<Key, Value>::traverse(Visit visit) const {
    if (!visit) return std::unexpected("Не задана функция обхода");
    if (!tree || !compare) return std::unexpected("Не задано дерево или функция сравнения");
    std::unique_ptr<BinarySearchTreeBase<Pair>> copy(tree->copy());
    while (!copy->is_empty()) {
        auto pair = copy->extract_top();
        if (!pair) return std::unexpected(pair.error());
        visit(pair->key, pair->value);
    }
    return {};
}

template <typename Key, typename Value>
BinaryTreeDictionaryStorage<Key, Value>* BinaryTreeDictionaryStorage<Key, Value>::copy() const {
    return new BinaryTreeDictionaryStorage<Key, Value>(*this);
}
