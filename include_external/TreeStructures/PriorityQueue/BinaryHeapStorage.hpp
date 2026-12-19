#ifndef BINARY_HEAP_STORAGE_HPP
#define BINARY_HEAP_STORAGE_HPP

#include <expected>
#include <string>

#include "../Abstract/IPriorityQueueStorage.hpp"
#include "../BinaryHeap/BinaryHeap.hpp"

template <typename T>
class BinaryHeapStorage : public IPriorityQueueStorage<T> {
public:
    using Comparator = typename BinaryHeap<T>::Comparator;
    using Transform = typename IPriorityQueueStorage<T>::Transform;
    using Predicate = typename IPriorityQueueStorage<T>::Predicate;
private:
    BinaryHeap<T> heap;

    explicit BinaryHeapStorage(BinaryHeap<T>&& heap);

public:
    BinaryHeapStorage(Comparator compare = default_compare<T>);
    ~BinaryHeapStorage() override = default;

    BinaryHeapStorage(const BinaryHeapStorage& other) = default;
    BinaryHeapStorage& operator=(const BinaryHeapStorage& other) = default;
    BinaryHeapStorage(BinaryHeapStorage&& other) = default;
    BinaryHeapStorage& operator=(BinaryHeapStorage&& other) = default;

    std::expected<void, std::string> add(const T& value) override;
    std::expected<const T*, std::string> top() const override;
    std::expected<T, std::string> extract_top() override;

    bool contains(const T& value) const override;
    bool is_empty() const override;
    std::size_t get_size() const override;
    void clear() override;

    BinaryHeapStorage* copy() const override;
    std::expected<IPriorityQueueStorage<T>*, std::string> map(Transform transform) const override;
    std::expected<IPriorityQueueStorage<T>*, std::string> where(Predicate predicate) const override;
};

#include "BinaryHeapStorage.tpp"

#endif // BINARY_HEAP_STORAGE_HPP
