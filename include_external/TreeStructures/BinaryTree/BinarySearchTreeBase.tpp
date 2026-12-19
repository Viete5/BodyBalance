#include "BinarySearchTreeBase.hpp"
#include "../tools/TreeTraversals.hpp"

#include <memory>
#include <iostream>
#include <ostream>

template <typename T>
BinarySearchTreeBase<T>::Node::Node(const T& data)
    : data(data), left(nullptr), right(nullptr), height(1) {}

template <typename T>
typename BinarySearchTreeBase<T>::Node*
BinarySearchTreeBase<T>::copy(Node* other_root) const {
    std::size_t count = 0;
    return copy(other_root, count);
}

template <typename T>
typename BinarySearchTreeBase<T>::Node*
BinarySearchTreeBase<T>::copy(Node* other_root, std::size_t& count) const {
    if (!other_root) return nullptr;

    auto deleter = [this](Node* node) { clear(node); };
    std::unique_ptr<Node, decltype(deleter)> new_root(new Node(other_root->data), deleter);
    new_root->height = other_root->height;
    new_root->left = copy(other_root->left, count);
    new_root->right = copy(other_root->right, count);

    ++count;
    return new_root.release();
}

template <typename T>
void BinarySearchTreeBase<T>::clear(Node* node) const {
    if (!node) return;

    clear(node->left);
    clear(node->right);
    delete node;
}

template <typename T>
typename BinarySearchTreeBase<T>::Node*
BinarySearchTreeBase<T>::find_node(Node* node, const T& data) const {
    if (!compare) return nullptr;
    while (node) {
        int result = compare(data, node->data);
        if (result < 0) node = node->left;
        else if (result > 0) node = node->right;
        else return node;
    }

    return nullptr;
}

template <typename T>
bool BinarySearchTreeBase<T>::same_nodes(const Node* first, const Node* second) const {
    if (!first && !second) return true;
    if (!first || !second || !compare) return false;
    if (compare(first->data, second->data) != 0) return false;

    return same_nodes(first->left, second->left)
        && same_nodes(first->right, second->right);
}

template <typename T>
std::expected<void, std::string> BinarySearchTreeBase<T>::map_nodes(Node* node, BinarySearchTreeBase<T>* result, Transform transform) const {
    if (!node) return {};
    auto added = result->add(transform(node->data));
    if (!added) return added;
    auto left = map_nodes(node->left, result, transform);
    if (!left) return left;
    return map_nodes(node->right, result, transform);
}


template <typename T>
void BinarySearchTreeBase<T>::where_nodes(Node* node, BinarySearchTreeBase<T>* result, Predicate predicate) const {
    if (!node) return;

    if (predicate(node->data)) result->add(node->data);
    where_nodes(node->left, result, predicate);
    where_nodes(node->right, result, predicate);
}

template <typename T>
template <typename Y>
void BinarySearchTreeBase<T>::reduce_nodes(Node* node, Y& result, Reducer<Y> function) const {
    if (!node) return;
    reduce_nodes(node->left, result, function);
    result = function(node->data, result);
    reduce_nodes(node->right, result, function);
}

template <typename T>
void BinarySearchTreeBase<T>::save_nodes(Node* node, std::string& result, StringConverter converter) const {
    if (!node) return;
    save_nodes(node->left, result, converter);
    result += converter(node->data);
    result += ' ';
    save_nodes(node->right, result, converter);
}

template <typename T>
BinarySearchTreeBase<T>::BinarySearchTreeBase(Comparator compare)
    : root(nullptr), size(0), compare(compare) {
}

template <typename T>
BinarySearchTreeBase<T>::~BinarySearchTreeBase() {
    clear();
}

template <typename T>
BinarySearchTreeBase<T>::BinarySearchTreeBase(const BinarySearchTreeBase& other)
    : root(copy(other.root)), size(other.size), compare(other.compare) {}

template <typename T>
BinarySearchTreeBase<T>& BinarySearchTreeBase<T>::operator=(const BinarySearchTreeBase& other) {
    if (this == &other) return *this;

    Node* new_root = copy(other.root);
    clear();
    root = new_root;
    size = other.size;
    compare = other.compare;

    return *this;
}

template <typename T>
BinarySearchTreeBase<T>::BinarySearchTreeBase(BinarySearchTreeBase&& other) noexcept
    : root(other.root), size(other.size), compare(other.compare) {
    other.root = nullptr;
    other.size = 0;
}

template <typename T>
BinarySearchTreeBase<T>& BinarySearchTreeBase<T>::operator=(BinarySearchTreeBase&& other) noexcept {
    if (this == &other) return *this;

    clear();
    root = other.root;
    size = other.size;
    compare = other.compare;
    other.root = nullptr;
    other.size = 0;

    return *this;
}

template <typename T>
std::expected<T*, std::string> BinarySearchTreeBase<T>::get(const T& data) {
    Node* node = find_node(root, data);
    if (!node) return std::unexpected("Значение отсутствует в дереве");
    return &node->data;
}

template <typename T>
std::expected<const T*, std::string> BinarySearchTreeBase<T>::get(const T& data) const {
    Node* node = find_node(root, data);
    if (!node) return std::unexpected("Значение отсутствует в дереве");
    return &node->data;
}

template <typename T>
std::expected<BinarySearchTreeBase<T>*, std::string> BinarySearchTreeBase<T>::get_subtree(const T& root_value) const {
    Node* node = find_node(root, root_value);
    if (!node) return std::unexpected("Значение отсутствует в дереве");

    std::unique_ptr<BinarySearchTreeBase<T>> result(create_empty());
    result->root = copy(node, result->size);
    return result.release();
}

template <typename T>
std::expected<const T*, std::string> BinarySearchTreeBase<T>::top() const {
    if (!root) return std::unexpected("Дерево пусто");

    Node* node = root;
    while (node->left) node = node->left;
    return &node->data;
}

template <typename T>
std::expected<T, std::string> BinarySearchTreeBase<T>::extract_top() {
    auto first = top();
    if (!first) return std::unexpected(first.error());
    T value = **first;
    remove(value);
    return value;
}

template <typename T>
bool BinarySearchTreeBase<T>::contains(const T& data) const {
    return find_node(root, data) != nullptr;
}

template <typename T>
bool BinarySearchTreeBase<T>::contains_subtree(const BinarySearchTreeBase& subtree) const {
    if (!subtree.root) return true;

    Node* node = find_node(root, subtree.root->data);
    return same_nodes(node, subtree.root);
}

template <typename T>
bool BinarySearchTreeBase<T>::contains_key(const T& data) const {
    return contains(data);
}

template <typename T>
std::size_t BinarySearchTreeBase<T>::get_size() const {
    return size;
}

template <typename T>
bool BinarySearchTreeBase<T>::is_empty() const {
    return size == 0;
}

template <typename T>
void BinarySearchTreeBase<T>::clear() {
    clear(root);
    root = nullptr;
    size = 0;
}

template <typename T>
std::expected<BinarySearchTreeBase<T>*, std::string> BinarySearchTreeBase<T>::map(Transform transform) const {
    if (!transform) {
        return copy();
    }

    std::unique_ptr<BinarySearchTreeBase<T>> result(create_empty());
    auto mapped = map_nodes(root, result.get(), transform);
    if (!mapped) return std::unexpected(mapped.error());
    return result.release();
}

template <typename T>
std::expected<BinarySearchTreeBase<T>*, std::string> BinarySearchTreeBase<T>::where(Predicate predicate) const {
    if (!predicate) return std::unexpected("Не задано условие отбора");

    std::unique_ptr<BinarySearchTreeBase<T>> result(create_empty());
    where_nodes(root, result.get(), predicate);
    return result.release();
}

template <typename T>
template <typename Y>
std::expected<Y, std::string> BinarySearchTreeBase<T>::reduce(Reducer<Y> function, const Y& initial) const {
    if (!function) return std::unexpected("Не задана функция свёртки");

    Y result = initial;
    reduce_nodes(root, result, function);
    return result;
}

template <typename T>
std::expected<std::string, std::string> BinarySearchTreeBase<T>::to_string(StringConverter converter) const {
    if (!converter) return std::unexpected("Не задано преобразование в строку");

    std::string result;
    save_nodes(root, result, converter);
    if (!result.empty()) result.pop_back();

    return result;
}

template <typename T>
std::expected<void, std::string> BinarySearchTreeBase<T>::traverse(Visit visit, Traversal traversal) const {
    if (!traversal || !visit) return std::unexpected("Не задана функция обхода");
    traversal(root, visit);
    return {};
}

template <typename T>
std::expected<void, std::string> BinarySearchTreeBase<T>::print_structure(
    std::ostream& out, StringConverter converter, std::size_t max_depth) const {
    if (!converter) return std::unexpected("Не задано преобразование в строку");
    if (max_depth > 5) return std::unexpected("Максимальная глубина равна 5");
    if (!root) { out << "[пусто]\n"; return {}; }

    mutable_array_sequence<const Node*> level;
    level.append(root);
    mutable_array_sequence<mutable_array_sequence<std::string>> levels;
    bool more = false;
    for (std::size_t depth = 0; depth <= max_depth; ++depth) {
        mutable_array_sequence<const Node*> next;
        mutable_array_sequence<std::string> values;
        more = false;
        for (int i = 0; i < level.get_length(); ++i) {
            const Node* node = level.at_unchecked(i);
            std::string value = node ? converter(node->data) : "";
            values.append(node && value.empty() ? "\"\"" : value);
            next.append(node ? node->left : nullptr);
            next.append(node ? node->right : nullptr);
            if (node && (node->left || node->right)) more = true;
        }
        levels.append(values);
        if (!more) break;
        level = next;
    }
    print_tree_levels(out, levels);
    if (more) out << "... (ниже есть узлы)\n";
    return {};
}
