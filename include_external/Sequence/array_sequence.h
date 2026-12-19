#ifndef ARRAY_SEQUENCE_H
#define ARRAY_SEQUENCE_H

#include "dynamic_array.h"
#include "sequence.h"

template <typename T>
class array_sequence : public sequence<T> {
public:
    array_sequence (const T* items, int count);
    array_sequence();
    array_sequence(int count);
    array_sequence(const array_sequence<T> &array_seq);
    array_sequence& operator=(const array_sequence&) = default;
    array_sequence(array_sequence&&) noexcept = default;
    array_sequence& operator=(array_sequence&&) noexcept = default;
    ~array_sequence() override = default;

    virtual std::expected<const T*, std::string> get_first() const override;
    virtual std::expected<const T*, std::string> get_last() const override;
    virtual std::expected<T*, std::string> operator[](int index);
    virtual std::expected<const T*, std::string> operator[](int index) const;
    // Для индексов, уже проверенных вызывающим кодом.
    T& at_unchecked(int index) { return items.at_unchecked(index); }
    const T& at_unchecked(int index) const { return items.at_unchecked(index); }
    virtual int get_length() const override;
    std::expected<T, std::string> pop();
    virtual std::expected<sequence<T>*, std::string> get_subsequence(int start_index, int end_index) const override;
    
    virtual sequence<T>* append(const T& item) override;
    virtual sequence<T>* prepend(const T& item) override;
    virtual std::expected<sequence<T>*, std::string> insert_at(const T& item, int index) override;
    virtual std::expected<sequence<T>*, std::string> concat(const sequence <T> *arr) override;

    IEnumerator<T>* get_enumerator() const override;

    virtual array_sequence<T>* create_empty() const override = 0;
protected:
    dynamic_array<T> items;

    virtual array_sequence<T>* instance() = 0;
    virtual array_sequence<T>* clone() const = 0;
};

#include "array_sequence.tpp"

#endif //ARRAY_SEQUENCE_H
