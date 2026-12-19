#include "list_sequence.h"
#include <memory>

template <typename T>
list_sequence<T>::list_sequence(const T* source, int count) : items(source, count) {}

template <typename T>
list_sequence<T>::list_sequence() {}

template <typename T>
list_sequence<T>::list_sequence(const list_sequence<T>& other) : items(other.items) {}

template <typename T>
std::expected<const T*, std::string> list_sequence<T>::get_first() const {
    return items.get_first();
}

template <typename T>
std::expected<const T*, std::string> list_sequence<T>::get_last() const {
    return items.get_last();
}

template <typename T>
int list_sequence<T>::get_length() const {
    return items.get_size();
}

template <typename T>
IEnumerator<T>* list_sequence<T>::get_enumerator() const {
    return items.get_enumerator();
}

template <typename T>
std::expected<sequence<T>*, std::string> list_sequence<T>::get_subsequence(int start_index, int end_index) const {
    if (start_index < 0 || end_index < start_index || end_index > get_length())
        return std::unexpected("Диапазон вне последовательности");
    std::unique_ptr<list_sequence<T>> result(create_empty());
    auto range = items.get_sub_list(start_index, end_index);
    if (!range) return std::unexpected(range.error());
    std::unique_ptr<linked_list<T>> list(*range);
    result->items = std::move(*list);
    return result.release();
}

template <typename T>
sequence<T>* list_sequence<T>::append(const T& item) {
    auto* result = instance();
    std::unique_ptr<list_sequence<T>> owner(result == this ? nullptr : result);
    result->items.append(item);
    owner.release();
    return result;
}

template <typename T>
sequence<T>* list_sequence<T>::prepend(const T& item) {
    auto* result = instance();
    std::unique_ptr<list_sequence<T>> owner(result == this ? nullptr : result);
    result->items.prepend(item);
    owner.release();
    return result;
}

template <typename T>
std::expected<sequence<T>*, std::string> list_sequence<T>::insert_at(const T& item, int index) {
    if (index < 0 || index > get_length()) return std::unexpected("Индекс вне последовательности");
    auto* result = instance();
    std::unique_ptr<list_sequence<T>> owner(result == this ? nullptr : result);
    auto inserted = result->items.insert_at(item, index);
    if (!inserted) return std::unexpected(inserted.error());
    owner.release();
    return result;
}

template <typename T>
std::expected<sequence<T>*, std::string> list_sequence<T>::concat(const sequence<T>* other) {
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
    std::unique_ptr<list_sequence<T>> owner(result == this ? nullptr : result);
    it.reset(values.get_enumerator());
    while (it->move_next()) {
        auto item = it->get_current();
        if (!item) return std::unexpected(item.error());
        result->items.append(**item);
    }
    owner.release();
    return result;
}
