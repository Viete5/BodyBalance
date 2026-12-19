#include "array_sequence.h"
#include <memory>
#include "linked_list.h"

template <typename T>
array_sequence<T>::array_sequence(const T* source, int count) : items(source, count) {}

template <typename T>
array_sequence<T>::array_sequence() : items(0) {}

template <typename T>
array_sequence<T>::array_sequence(int count) : items(count) {}

template <typename T>
array_sequence<T>::array_sequence(const array_sequence<T>& other) : items(other.items) {}

template <typename T>
std::expected<const T*, std::string> array_sequence<T>::get_first() const {
    return items[0];
}

template <typename T>
std::expected<const T*, std::string> array_sequence<T>::get_last() const {
    return items[get_length() - 1];
}

template <typename T>
int array_sequence<T>::get_length() const {
    return items.get_size();
}

template <typename T>
IEnumerator<T>* array_sequence<T>::get_enumerator() const {
    return items.get_enumerator();
}

template <typename T>
std::expected<T*, std::string> array_sequence<T>::operator[](int index) {
    return items[index];
}

template <typename T>
std::expected<const T*, std::string> array_sequence<T>::operator[](int index) const {
    return items[index];
}

template <typename T>
std::expected<T, std::string> array_sequence<T>::pop() {
    auto last = get_last();
    if (!last) return std::unexpected(last.error());
    T value = **last;
    auto resized = items.resize(get_length() - 1);
    if (!resized) return std::unexpected(resized.error());
    return value;
}

template <typename T>
std::expected<sequence<T>*, std::string> array_sequence<T>::get_subsequence(int start_index, int end_index) const {
    if (start_index < 0 || end_index < start_index || end_index > get_length())
        return std::unexpected("Диапазон вне последовательности");
    std::unique_ptr<array_sequence<T>> result(create_empty());
    const int count = end_index - start_index;
    if (auto resized = result->items.resize(count); !resized)
        return std::unexpected(resized.error());
    for (int i = 0; i < count; ++i)
        result->at_unchecked(i) = at_unchecked(start_index + i);
    return result.release();
}

template <typename T>
sequence<T>* array_sequence<T>::append(const T& item) {
    T value(item);
    auto* result = instance();
    std::unique_ptr<array_sequence<T>> owner(result == this ? nullptr : result);
    const int length = result->get_length();
    result->items.resize(length + 1);
    result->at_unchecked(length) = value;
    owner.release();
    return result;
}

template <typename T>
sequence<T>* array_sequence<T>::prepend(const T& item) {
    T value(item);
    auto* result = instance();
    std::unique_ptr<array_sequence<T>> owner(result == this ? nullptr : result);
    const int length = result->get_length();
    result->items.resize(length + 1);
    for (int i = length; i > 0; --i)
        result->at_unchecked(i) = result->at_unchecked(i - 1);
    result->at_unchecked(0) = value;
    owner.release();
    return result;
}

template <typename T>
std::expected<sequence<T>*, std::string> array_sequence<T>::insert_at(const T& item, int index) {
    if (index < 0 || index > get_length()) return std::unexpected("Индекс вне последовательности");
    T value(item);
    auto* result = instance();
    std::unique_ptr<array_sequence<T>> owner(result == this ? nullptr : result);
    const int length = result->get_length();
    result->items.resize(length + 1);
    for (int i = length; i > index; --i)
        result->at_unchecked(i) = result->at_unchecked(i - 1);
    result->at_unchecked(index) = value;
    owner.release();
    return result;
}

template <typename T>
std::expected<sequence<T>*, std::string> array_sequence<T>::concat(const sequence<T>* other) {
    if (!other) return std::unexpected("Отсутствует последовательность");
    std::unique_ptr<IEnumerator<T>> it(other->get_enumerator());
    // Читаем исходные элементы до изменения, в том числе при concat(this).
    linked_list<T> values;
    while (it->move_next()) {
        auto item = it->get_current();
        if (!item) return std::unexpected(item.error());
        values.append(**item);
    }
    auto* result = instance();
    std::unique_ptr<array_sequence<T>> owner(result == this ? nullptr : result);
    it.reset(values.get_enumerator());
    while (it->move_next()) {
        auto item = it->get_current();
        if (!item) return std::unexpected(item.error());
        const int length = result->get_length();
        result->items.resize(length + 1);
        result->at_unchecked(length) = **item;
    }
    owner.release();
    return result;
}
