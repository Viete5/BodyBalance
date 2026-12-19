#include "linked_list.h"
#include <memory>
#include <utility>

template <typename T>
linked_list<T>::linked_list(const T* items, int count) : linked_list() {
    if (!items) return;
    for (int i = 0; i < count; ++i) {
        append(items[i]);
    }
}

template <typename T>
linked_list<T>::linked_list() : head(nullptr), tail(nullptr), size(0) {}

template <typename T>
linked_list<T>::linked_list(const linked_list<T> &list) : linked_list() {
    node* current = list.head;
    while (current != nullptr) {
        this->append(current->data);
        current = current->next;
    }
}

template <typename T>
linked_list<T>& linked_list<T>::operator=(const linked_list& other) {
    if (this != &other) {
        linked_list copy(other);
        swap(copy);
    }
    return *this;
}

template <typename T>
linked_list<T>::linked_list(linked_list&& other) noexcept : linked_list() {
    swap(other);
}

template <typename T>
linked_list<T>& linked_list<T>::operator=(linked_list&& other) noexcept {
    if (this != &other) {
        linked_list moved(std::move(other));
        swap(moved);
    }
    return *this;
}

template <typename T>
void linked_list<T>::swap(linked_list& other) noexcept {
    std::swap(head, other.head);
    std::swap(tail, other.tail);
    std::swap(size, other.size);
}

template <typename T>
linked_list<T>::~linked_list() {
    node* current = head;
    while (current != nullptr) {
        node* next = current->next;
        delete current;
        current = next;
    }
}

template <typename T>
std::expected<const T*, std::string> linked_list<T>::get_first() const {
    if (head==nullptr) return std::unexpected("Индекс или диапазон вне границ");
    return &head->data;
}

template <typename T>
std::expected<const T*, std::string> linked_list<T>::get_last() const {
    if (head==nullptr) return std::unexpected("Индекс или диапазон вне границ");
    return &tail->data;
}

template <typename T>
int linked_list<T>::get_size() const {
    return size;
}

template <typename T>
void linked_list<T>::append(const T& item) {
    node *new_node = new node{item,nullptr};
    ++size;

    if (head == nullptr) {
        head = tail = new_node;
        return;
    }

    tail->next = new_node;
    tail = new_node;
}

template <typename T>
void linked_list<T>::prepend(const T& item) {
    node* new_node = new node{item, head};
    head = new_node;
    
    if (tail == nullptr) {
        tail = new_node;
    }
    
    ++size;
}

template <typename T>
std::expected<void, std::string> linked_list<T>::insert_at(const T& item, int index) {
    if (index<0) return std::unexpected("Индекс или диапазон вне границ");

    int count = 0;

    node **current = &this->head;
    while (*current && count < index) {
        current = &(*current)->next;
        ++count;
    }

    if (count < index) return std::unexpected("Индекс или диапазон вне границ");

    *current = new node{item, (*current)};
    if ((*current)->next == nullptr) {
        this->tail = *current;
    }
    ++size;
    return {};
}


template <typename T>
linked_list<T>* linked_list<T>::concat(const linked_list<T> &list) const {
    auto result = std::make_unique<linked_list<T>>(*this);
    
    node *current = list.head;
    while (current) {
        result->append(current->data);
        current = current->next;
    }
    
    return result.release();
}

template <typename T>
std::expected<linked_list<T>*, std::string> linked_list<T>::get_sub_list(int start_index, int end_index) const {
    if (start_index < 0 || end_index > size || start_index > end_index) {
        return std::unexpected("Индекс или диапазон вне границ");
    }

    auto new_list = std::make_unique<linked_list<T>>();
    
    node* current = head;
    for (int i = 0; i < start_index; ++i) {
        current = current->next;
    }

    for (int i = start_index; i < end_index; ++i) {
        new_list->append(current->data);
        current = current->next;
    }

    return new_list.release();
}



template <typename T>
bool linked_list<T>::list_enumerator::move_next() {
    if (!started) {
        started = true;
    } else if (current != nullptr) {
        current = current->next;
    }
    return current != nullptr;
}

template <typename T>
std::expected<const T*, std::string> linked_list<T>::list_enumerator::get_current() const{
    if (!started || current == nullptr) {
        return std::unexpected("Индекс или диапазон вне границ");
    }
    return &current->data;
}

template <typename T>
IEnumerator<T>* linked_list<T>::get_enumerator() const {
    return new list_enumerator(head);
}