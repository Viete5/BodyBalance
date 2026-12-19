#include "sequence_functions.h"

#include <memory>
#include <vector>

template <typename T>
std::expected<sequence<sequence<T>*>*, std::string> split(
    const sequence<T>* seq, bool (*split_func)(const T&)) {
    if (!seq || !split_func) return std::unexpected("Не задана последовательность или условие разбиения");
    auto result = std::make_unique<mutable_list_sequence<sequence<T>*>>();
    std::vector<std::unique_ptr<sequence<T>>> fragments;
    fragments.emplace_back(seq->create_empty());
    std::unique_ptr<IEnumerator<T>> it(seq->get_enumerator());
    while (it->move_next()) {
        auto item = it->get_current();
        if (!item) return std::unexpected(item.error());
        if (split_func(**item)) {
            fragments.emplace_back(seq->create_empty());
        } else {
            auto& current = fragments.back();
            auto* next = current->append(**item);
            if (next != current.get()) current.reset(next);
        }
    }
    for (auto& fragment : fragments) result->append(fragment.get());
    for (auto& fragment : fragments) fragment.release();
    return result.release();
}

template <typename T>
std::expected<sequence<sequence<T>*>*, std::string> zipN(const sequence<sequence<T>*>* sequences) {
    if (!sequences) return std::unexpected("Не задан набор последовательностей");
    auto result = std::make_unique<mutable_list_sequence<sequence<T>*>>();
    std::vector<std::unique_ptr<IEnumerator<T>>> iterators;
    std::unique_ptr<IEnumerator<sequence<T>*>> outer(sequences->get_enumerator());
    const sequence<T>* prototype = nullptr;
    while (outer->move_next()) {
        auto row = outer->get_current();
        if (!row) return std::unexpected(row.error());
        if (!**row) return std::unexpected("В наборе отсутствует последовательность");
        if (!prototype) prototype = **row;
        iterators.emplace_back((**row)->get_enumerator());
    }
    std::vector<std::unique_ptr<sequence<T>>> rows;
    while (prototype) {
        bool ready = true;
        for (auto& it : iterators) {
            if (!it->move_next()) {
                ready = false;
                break;
            }
        }
        if (!ready) break;
        std::unique_ptr<sequence<T>> row(prototype->create_empty());
        for (auto& it : iterators) {
            auto item = it->get_current();
            if (!item) return std::unexpected(item.error());
            auto* next = row->append(**item);
            if (next != row.get()) row.reset(next);
        }
        rows.push_back(std::move(row));
    }
    for (auto& row : rows) result->append(row.get());
    for (auto& row : rows) row.release();
    return result.release();
}

template <typename T>
std::expected<sequence<sequence<T>*>*, std::string> unzipN(const sequence<sequence<T>*>* sequences) {
    if (!sequences) return std::unexpected("Не задан набор последовательностей");
    auto result = std::make_unique<mutable_list_sequence<sequence<T>*>>();
    std::unique_ptr<IEnumerator<sequence<T>*>> outer(sequences->get_enumerator());
    if (!outer->move_next()) return result.release();
    auto first = outer->get_current();
    if (!first) return std::unexpected(first.error());
    if (!**first) return std::unexpected("В наборе отсутствует последовательность");
    std::vector<std::unique_ptr<mutable_list_sequence<T>>> columns;
    for (int i = 0; i < (**first)->get_length(); ++i)
        columns.push_back(std::make_unique<mutable_list_sequence<T>>());

    do {
        auto row = outer->get_current();
        if (!row) return std::unexpected(row.error());
        if (!**row) return std::unexpected("В наборе отсутствует последовательность");
        std::unique_ptr<IEnumerator<T>> it((**row)->get_enumerator());
        for (auto& column : columns) {
            if (!it->move_next()) break;
            auto item = it->get_current();
            if (!item) return std::unexpected(item.error());
            column->append(**item);
        }
    } while (outer->move_next());

    for (auto& column : columns) result->append(column.get());
    for (auto& column : columns) column.release();
    return result.release();
}
