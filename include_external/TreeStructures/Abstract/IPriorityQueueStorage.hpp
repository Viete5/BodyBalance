#ifndef IPRIORITY_QUEUE_STORAGE_HPP
#define IPRIORITY_QUEUE_STORAGE_HPP

#include <expected>
#include <string>

#include <cstddef>

template <typename T>
class IPriorityQueueStorage {
public:
    using Transform = T (*)(const T&);
    using Predicate = bool (*)(const T&);

    virtual ~IPriorityQueueStorage() = default;

    virtual std::expected<void, std::string> add(const T& value) = 0;
    virtual std::expected<const T*, std::string> top() const = 0;
    virtual std::expected<T, std::string> extract_top() = 0;

    virtual bool contains(const T& value) const = 0;
    virtual bool is_empty() const = 0;
    virtual std::size_t get_size() const = 0;
    virtual void clear() = 0;

    virtual IPriorityQueueStorage* copy() const = 0;
    virtual std::expected<IPriorityQueueStorage*, std::string> map(Transform transform) const = 0;
    virtual std::expected<IPriorityQueueStorage*, std::string> where(Predicate predicate) const = 0;
};

#endif // IPRIORITY_QUEUE_STORAGE_HPP
