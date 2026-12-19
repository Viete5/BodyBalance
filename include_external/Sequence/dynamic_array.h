#ifndef DYNAMIC_ARRAY_H
#define DYNAMIC_ARRAY_H

#include "IEnumerator.h"
#include <memory>

template <typename T>
class dynamic_array {
public:
    dynamic_array(const T* items, int count); // Копировать элементы изпереданного массива
    dynamic_array(int count); // Создать массив заданной длины
    dynamic_array(const dynamic_array<T> &dyn_arr); // Копирующий конструктор
    dynamic_array& operator=(const dynamic_array& other);
    dynamic_array(dynamic_array&& other) noexcept;
    dynamic_array& operator=(dynamic_array&& other) noexcept;
    ~dynamic_array() = default;

    // Индекс должен принадлежать диапазону [0, get_size()).
    T& at_unchecked(int index) { return data[index]; }
    const T& at_unchecked(int index) const { return data[index]; }

    std::expected<T*, std::string> operator[](int index);
    std::expected<const T*, std::string> operator[](int index) const; // Получить элемент по индексу
    int get_size() const; // Получить размер массива
    int get_capacity() const;

    std::expected<void, std::string> set(int index, const T& value); // Задать элемент по индексу
    std::expected<void, std::string> resize(int new_size); // Изменить размер массива

    IEnumerator<T>* get_enumerator() const;
private:
    std::unique_ptr<T[]> data;
    int size;
    int capacity;

    void size_up(int min_capacity); 

    class array_enumerator : public IEnumerator<T> {
        public:
            array_enumerator(T* items, int count) : data(items), size(count), current_index(-1) {}
            bool move_next() override;
            std::expected<const T*, std::string> get_current() const override;
        private:
            T* data;
            int size;
            int current_index;
    };
};

#include "dynamic_array.tpp"

#endif //DYNAMIC_ARRAY_H
