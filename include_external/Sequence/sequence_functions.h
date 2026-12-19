#ifndef SEQUENCE_FUNCTIONS_H
#define SEQUENCE_FUNCTIONS_H

#include "mutable_list_sequence.h"

template <typename T>
std::expected<sequence<sequence<T>*>*, std::string> split(const sequence<T>* seq, bool (*split_func)(const T&));
template <typename T>
std::expected<sequence<sequence<T>*>*, std::string> zipN(const std::expected<sequence<sequence<T>*>*, std::string> sequences);
template <typename T>
std::expected<sequence<sequence<T>*>*, std::string> unzipN(const std::expected<sequence<sequence<T>*>*, std::string> sequences);

#include "sequence_functions.tpp"

#endif // SEQUENCE_FUNCTIONS_H