#include "sequence.h"
#include <memory>

template <typename T>
std::expected<sequence<T>*, std::string> sequence<T>::slice(int index, int count, const sequence<T>* seq) const {
    const int length = get_length();
    const int start = index < 0 ? length + index : index;
    if (start < 0 || start >= length) return std::unexpected("Индекс вне последовательности");
    if (count < 0) return std::unexpected("Количество элементов не может быть отрицательным");

    std::unique_ptr<sequence<T>> result(create_empty());
    auto append = [&](const T& item) {
        auto* next = result->append(item);
        if (next != result.get()) result.reset(next);
    };
    std::unique_ptr<IEnumerator<T>> it(get_enumerator());
    for (int i = 0; i < start && it->move_next(); ++i) {
        auto item = it->get_current();
        if (!item) return std::unexpected(item.error());
        append(**item);
    }
    if (seq) {
        std::unique_ptr<IEnumerator<T>> inserted(seq->get_enumerator());
        while (inserted->move_next()) {
            auto item = inserted->get_current();
            if (!item) return std::unexpected(item.error());
            append(**item);
        }
    }
    for (int i = 0; i < count && it->move_next(); ++i) {}
    while (it->move_next()) {
        auto item = it->get_current();
        if (!item) return std::unexpected(item.error());
        append(**item);
    }
    return result.release();
}

template <typename T>
std::expected<sequence<T>*, std::string> sequence<T>::where(bool (*predicate)(const T&)) const {
    if (!predicate) return std::unexpected("Не задано условие отбора");
    std::unique_ptr<sequence<T>> result(create_empty());
    std::unique_ptr<IEnumerator<T>> it(get_enumerator());
    while (it->move_next()) {
        auto item = it->get_current();
        if (!item) return std::unexpected(item.error());
        if (predicate(**item)) {
            auto* next = result->append(**item);
            if (next != result.get()) result.reset(next);
        }
    }
    return result.release();
}

template <typename T>
std::expected<int, std::string> sequence<T>::find(bool (*predicate)(const T&)) const {
    if (!predicate) return std::unexpected("Не задано условие поиска");
    std::unique_ptr<IEnumerator<T>> it(get_enumerator());
    int index = 0;
    while (it->move_next()) {
        auto item = it->get_current();
        if (!item) return std::unexpected(item.error());
        if (predicate(**item)) return index;
        ++index;
    }
    return -1;
}
