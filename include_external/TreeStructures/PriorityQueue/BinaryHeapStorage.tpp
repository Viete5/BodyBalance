#include "BinaryHeapStorage.hpp"

#include <utility>

template <typename T>
BinaryHeapStorage<T>::BinaryHeapStorage(BinaryHeap<T>&& heap)
    : heap(std::move(heap)) {}

template <typename T>
BinaryHeapStorage<T>::BinaryHeapStorage(Comparator compare)
    : heap(compare) {}

template <typename T>
std::expected<void, std::string> BinaryHeapStorage<T>::add(const T& value) {
    return heap.add(value);
}

template <typename T>
std::expected<const T*, std::string> BinaryHeapStorage<T>::top() const {
    return heap.top();
}

template <typename T>
std::expected<T, std::string> BinaryHeapStorage<T>::extract_top() {
    return heap.extract_top();
}

template <typename T>
bool BinaryHeapStorage<T>::contains(const T& value) const {
    return heap.contains(value);
}

template <typename T>
bool BinaryHeapStorage<T>::is_empty() const {
    return heap.is_empty();
}

template <typename T>
std::size_t BinaryHeapStorage<T>::get_size() const {
    return heap.get_size();
}

template <typename T>
void BinaryHeapStorage<T>::clear() {
    heap.clear();
}

template <typename T>
BinaryHeapStorage<T>* BinaryHeapStorage<T>::copy() const {
    return new BinaryHeapStorage<T>(*this);
}

template <typename T>
std::expected<IPriorityQueueStorage<T>*, std::string> BinaryHeapStorage<T>::map(Transform transform) const {
    auto mapped = heap.map(transform);
    if (!mapped) return std::unexpected(mapped.error());
    return new BinaryHeapStorage<T>(std::move(*mapped));
}

template <typename T>
std::expected<IPriorityQueueStorage<T>*, std::string> BinaryHeapStorage<T>::where(Predicate predicate) const {
    auto filtered = heap.where(predicate);
    if (!filtered) return std::unexpected(filtered.error());
    return new BinaryHeapStorage<T>(std::move(*filtered));
}
