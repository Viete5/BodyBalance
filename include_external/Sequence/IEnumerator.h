#ifndef IENUMERATOR_H
#define IENUMERATOR_H

#include <expected>
#include <string>

template <typename T>
class IEnumerator {
public:
    virtual bool move_next() = 0;
    virtual std::expected<const T*, std::string> get_current() const = 0;
    virtual ~IEnumerator() {}
};

template <typename T>
class IEnumerable {
public:
    virtual IEnumerator<T>* get_enumerator() const = 0;
    virtual ~IEnumerable() {}
};

#endif //IENUMERATOR_H