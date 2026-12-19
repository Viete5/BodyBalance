#include "PriorityQueue.hpp"

#include <memory>

template <typename T>
PriorityQueue<T>::PriorityQueue(IPriorityQueueStorage<T>* storage)
    : storage(storage) {
}

template <typename T>
PriorityQueue<T>::~PriorityQueue() {
    delete storage;
}

template <typename T>
PriorityQueue<T>::PriorityQueue(const PriorityQueue& other)
    : storage(other.storage ? other.storage->copy() : nullptr) {}

template <typename T>
PriorityQueue<T>& PriorityQueue<T>::operator=(const PriorityQueue& other) {
    if (this == &other) return *this;

    IPriorityQueueStorage<T>* new_storage = other.storage ? other.storage->copy() : nullptr;
    delete storage;
    storage = new_storage;

    return *this;
}

template <typename T>
PriorityQueue<T>::PriorityQueue(PriorityQueue&& other) noexcept
    : storage(other.storage) {
    other.storage = nullptr;
}

template <typename T>
PriorityQueue<T>& PriorityQueue<T>::operator=(PriorityQueue&& other) noexcept {
    if (this == &other) return *this;

    delete storage;
    storage = other.storage;
    other.storage = nullptr;

    return *this;
}

template <typename T>
std::expected<void, std::string> PriorityQueue<T>::push(const T& value) {
    if (!storage) return std::unexpected("Хранилище очереди не задано");
    return storage->add(value);
}

template <typename T>
std::expected<const T*, std::string> PriorityQueue<T>::top() const {
    if (empty()) return std::unexpected("Очередь пуста");
    return storage->top();
}

template <typename T>
std::expected<T, std::string> PriorityQueue<T>::pop() {
    if (empty()) return std::unexpected("Очередь пуста");
    return storage->extract_top();
}

template <typename T>
bool PriorityQueue<T>::contains(const T& value) const {
    return storage && storage->contains(value);
}

template <typename T>
bool PriorityQueue<T>::empty() const {
    return !storage || storage->is_empty();
}

template <typename T>
std::size_t PriorityQueue<T>::get_size() const {
    return storage ? storage->get_size() : 0;
}

template <typename T>
void PriorityQueue<T>::clear() {
    if (storage) storage->clear();
}

template <typename T>
std::expected<PriorityQueue<T>, std::string> PriorityQueue<T>::map(Transform transform) const {
    if (!storage) return std::unexpected("Хранилище очереди не задано");
    auto mapped = storage->map(transform);
    if (!mapped) return std::unexpected(mapped.error());
    return PriorityQueue<T>(*mapped);
}

template <typename T>
std::expected<PriorityQueue<T>, std::string> PriorityQueue<T>::where(Predicate predicate) const {
    if (!predicate) return std::unexpected("Не задано условие отбора");
    if (!storage) return std::unexpected("Хранилище очереди не задано");
    auto filtered = storage->where(predicate);
    if (!filtered) return std::unexpected(filtered.error());
    return PriorityQueue<T>(*filtered);
}

template <typename T>
template <typename Y>
std::expected<Y, std::string> PriorityQueue<T>::reduce(Reducer<Y> function, const Y& initial) const {
    if (!function) return std::unexpected("Не задана функция свёртки");

    Y result = initial;
    PriorityQueue<T> source(*this);

    while (!source.empty()) {
        auto value = source.pop();
        if (!value) return std::unexpected(value.error());
        result = function(*value, result);
    }

    return result;
}
