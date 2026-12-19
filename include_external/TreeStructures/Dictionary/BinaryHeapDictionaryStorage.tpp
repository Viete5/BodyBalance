#include "BinaryHeapDictionaryStorage.hpp"

#include <memory>

template <typename Key, typename Value>
BinaryHeapDictionaryStorage<Key, Value>::BinaryHeapDictionaryStorage(Comparator compare)
    : compare(compare), heap() {
}

template <typename Key, typename Value>
std::expected<void, std::string> BinaryHeapDictionaryStorage<Key, Value>::add(const Key& key, const Value& value) {
    if (!compare) return std::unexpected("Не задана функция сравнения");
    if (contains_key(key)) return std::unexpected("Значение уже существует");
    return heap.add(Pair(key, value, compare));
}

template <typename Key, typename Value>
void BinaryHeapDictionaryStorage<Key, Value>::remove(const Key& key) {
    if (compare) heap.remove(Pair(key, compare));
}

template <typename Key, typename Value>
std::expected<Value*, std::string> BinaryHeapDictionaryStorage<Key, Value>::get(const Key& key) {
    if (!compare) return std::unexpected("Не задана функция сравнения");
    auto pair = heap.get(Pair(key, compare));
    if (!pair) return std::unexpected(pair.error());
    return &(*pair)->value;
}

template <typename Key, typename Value>
std::expected<const Value*, std::string> BinaryHeapDictionaryStorage<Key, Value>::get(const Key& key) const {
    if (!compare) return std::unexpected("Не задана функция сравнения");
    auto pair = heap.get(Pair(key, compare));
    if (!pair) return std::unexpected(pair.error());
    return &(*pair)->value;
}

template <typename Key, typename Value>
bool BinaryHeapDictionaryStorage<Key, Value>::contains_key(const Key& key) const {
    return compare && heap.contains(Pair(key, compare));
}

template <typename Key, typename Value>
std::size_t BinaryHeapDictionaryStorage<Key, Value>::get_size() const {
    return heap.get_size();
}

template <typename Key, typename Value>
bool BinaryHeapDictionaryStorage<Key, Value>::is_empty() const {
    return heap.is_empty();
}

template <typename Key, typename Value>
void BinaryHeapDictionaryStorage<Key, Value>::clear() {
    heap.clear();
}

template <typename Key, typename Value>
std::expected<void, std::string> BinaryHeapDictionaryStorage<Key, Value>::traverse(Visit visit) const {
    if (!visit) return std::unexpected("Не задана функция обхода");

    BinaryHeap<Pair> copy(heap);
    while (!copy.is_empty()) {
        auto pair = copy.extract_top();
        if (!pair) return std::unexpected(pair.error());
        visit(pair->key, pair->value);
    }
    return {};
}

template <typename Key, typename Value>
BinaryHeapDictionaryStorage<Key, Value>* BinaryHeapDictionaryStorage<Key, Value>::copy() const {
    return new BinaryHeapDictionaryStorage<Key, Value>(*this);
}
