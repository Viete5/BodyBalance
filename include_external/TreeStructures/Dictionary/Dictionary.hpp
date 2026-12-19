#ifndef DICTIONARY_HPP
#define DICTIONARY_HPP

#include <expected>
#include <string>

#include "../Abstract/IDictionaryStorage.hpp"

template <typename Key, typename Value>
class Dictionary {
public:
    using Visit = typename IDictionaryStorage<Key, Value>::Visit;

private:
    IDictionaryStorage<Key, Value>* storage;

public:
    Dictionary(IDictionaryStorage<Key, Value>* storage);
    ~Dictionary();

    Dictionary(const Dictionary& other);
    Dictionary& operator=(const Dictionary& other);
    Dictionary(Dictionary&& other) noexcept;
    Dictionary& operator=(Dictionary&& other) noexcept;

    std::expected<void, std::string> add(const Key& key, const Value& value);
    void remove(const Key& key);
    std::expected<Value*, std::string> get(const Key& key);
    std::expected<const Value*, std::string> get(const Key& key) const;
    bool contains_key(const Key& key) const;
    std::size_t get_size() const;
    bool is_empty() const;
    void clear();
    std::expected<void, std::string> traverse(Visit visit) const;
};

#include "Dictionary.tpp"

#endif // DICTIONARY_HPP
