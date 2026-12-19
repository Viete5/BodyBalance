#include "dynamic_array.h"

#include <algorithm>
#include <limits>
#include <utility>
#include <type_traits>

template <typename T>
dynamic_array<T>::dynamic_array(const T* items, int count)
    : dynamic_array(items ? count : 0) {
    for (int i = 0; i < size; ++i) data[i] = items[i];
}

template <typename T>
dynamic_array<T>::dynamic_array(int count)
    : data(count > 0 ? std::make_unique<T[]>(count) : nullptr),
      size(std::max(count, 0)), capacity(size) {}

template <typename T>
dynamic_array<T>::dynamic_array(const dynamic_array& other)
    : data(other.capacity ? std::make_unique<T[]>(other.capacity) : nullptr),
      size(other.size), capacity(other.capacity) {
    for (int i = 0; i < size; ++i) data[i] = other.data[i];
}

template <typename T>
dynamic_array<T>& dynamic_array<T>::operator=(const dynamic_array& other) {
    if (this != &other) {
        dynamic_array copy(other);
        *this = std::move(copy);
    }
    return *this;
}

template <typename T>
dynamic_array<T>::dynamic_array(dynamic_array&& other) noexcept
    : data(std::move(other.data)), size(std::exchange(other.size, 0)),
      capacity(std::exchange(other.capacity, 0)) {}

template <typename T>
dynamic_array<T>& dynamic_array<T>::operator=(dynamic_array&& other) noexcept {
    if (this != &other) {
        data = std::move(other.data);
        size = std::exchange(other.size, 0);
        capacity = std::exchange(other.capacity, 0);
    }
    return *this;
}

template <typename T>
std::expected<T*, std::string> dynamic_array<T>::operator[](int index) {
    if (index >= size || index < 0) return std::unexpected("Индекс вне границ массива");
    return &data[index];
}

template <typename T>
std::expected<const T*, std::string> dynamic_array<T>::operator[](int index) const {
    if (index >= size || index < 0) return std::unexpected("Индекс вне границ массива");
    return &data[index];
}

template <typename T>
int dynamic_array<T>::get_size() const { return size; }

template <typename T>
int dynamic_array<T>::get_capacity() const { return capacity; }

template <typename T>
std::expected<void, std::string> dynamic_array<T>::set(int index, const T& value) {
    if (index >= size || index < 0) return std::unexpected("Индекс вне границ массива");
    data[index] = value;
    return {};
}

template <typename T>
void dynamic_array<T>::size_up(int min_capacity) {
    const int doubled = capacity <= std::numeric_limits<int>::max() / 2 ? capacity * 2 : capacity;
    const int new_capacity = std::max(doubled, min_capacity);
    auto new_data = std::make_unique<T[]>(new_capacity);
    for (int i = 0; i < size; ++i) new_data[i] = data[i];
    data = std::move(new_data);
    capacity = new_capacity;
}

template <typename T>
std::expected<void, std::string> dynamic_array<T>::resize(int new_size) {
    if (new_size < 0) return std::unexpected("Размер массива не может быть отрицательным");
    if (new_size > capacity) size_up(new_size);
    if constexpr (!std::is_trivially_destructible_v<T>) {
        for (int i = new_size; i < size; ++i) data[i] = T{};
    }
    size = new_size;
    return {};
}

template <typename T>
std::expected<const T*, std::string> dynamic_array<T>::array_enumerator::get_current() const {
    if (current_index < 0 || current_index >= size) return std::unexpected("Итератор вне последовательности");
    return &data[current_index];
}

template <typename T>
bool dynamic_array<T>::array_enumerator::move_next() {
    if (current_index < size) ++current_index;
    return current_index < size;
}

template <typename T>
IEnumerator<T>* dynamic_array<T>::get_enumerator() const {
    return new array_enumerator(data.get(), size);
}
