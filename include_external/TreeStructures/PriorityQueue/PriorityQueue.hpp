#ifndef PRIORITY_QUEUE_HPP
#define PRIORITY_QUEUE_HPP

#include <expected>
#include <string>

#include <cstddef>
#include "../Abstract/IPriorityQueueStorage.hpp"

template <typename T>
class PriorityQueue {
public:
    using Transform = T (*)(const T&);
    using Predicate = bool (*)(const T&);
    template <typename Y>
    using Reducer = Y (*)(const T&, const Y&);

private:
    IPriorityQueueStorage<T>* storage;

public:
    PriorityQueue(IPriorityQueueStorage<T>* storage);
    ~PriorityQueue();

    PriorityQueue(const PriorityQueue& other);
    PriorityQueue& operator=(const PriorityQueue& other);
    PriorityQueue(PriorityQueue&& other) noexcept;
    PriorityQueue& operator=(PriorityQueue&& other) noexcept;

    std::expected<void, std::string> push(const T& value);
    std::expected<const T*, std::string> top() const;
    std::expected<T, std::string> pop();

    bool contains(const T& value) const;
    bool empty() const;
    std::size_t get_size() const;
    void clear();

    std::expected<PriorityQueue, std::string> map(Transform transform) const;
    std::expected<PriorityQueue, std::string> where(Predicate predicate) const;
    template <typename Y>
    std::expected<Y, std::string> reduce(Reducer<Y> function, const Y& initial) const;
};

#include "PriorityQueue.tpp"

#endif // PRIORITY_QUEUE_HPP
