#ifndef SEQUENCE_H
#define SEQUENCE_H

#include "IEnumerator.h"

template <typename T>
class sequence : public IEnumerable<T> {
public:
    virtual ~sequence() {};

    virtual std::expected<const T*, std::string> get_first() const = 0;
    virtual std::expected<const T*, std::string> get_last() const = 0;

    // Полуоткрытый диапазон [start_index, end_index). Результатом владеет вызывающий код.
    virtual std::expected<sequence<T>*, std::string> get_subsequence(int start_index, int end_index) const = 0;
    virtual int get_length() const = 0;

    virtual sequence<T>* append(const T& item) = 0;
    virtual sequence<T>* prepend(const T& item) = 0;
    virtual std::expected<sequence<T>*, std::string> insert_at(const T& item, int index) = 0;
    virtual std::expected<sequence<T>*, std::string> concat(const sequence <T> *list) = 0;

    virtual IEnumerator<T>* get_enumerator() const override = 0;

    std::expected<sequence<T>*, std::string> slice(int index, int count, const sequence<T>* seq) const;
    std::expected<sequence<T>*, std::string> where(bool (*where_func)(const T&)) const;
    std::expected<int, std::string> find(bool (*find_func)(const T&)) const;

    virtual sequence<T>* create_empty() const = 0;
};

#include "sequence.tpp"

#endif //SEQUENCE_H