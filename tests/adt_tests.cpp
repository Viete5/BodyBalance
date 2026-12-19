#include "results.hpp"

#include <Graph/DirectedGraph.hpp>
#include <Graph/UndirectedGraph.hpp>
#include <Sequence/immutable_array_sequence.h>
#include <Sequence/mutable_array_sequence.h>
#include <Sequence/sequence_functions.h>
#include <TreeStructures/BinaryTree/BinarySearchTree.hpp>
#include <TreeStructures/Dictionary/BinaryHeapDictionaryStorage.hpp>
#include <TreeStructures/PriorityQueue/BinaryHeapStorage.hpp>
#include <TreeStructures/PriorityQueue/BinaryTreeStorage.hpp>
#include <TreeStructures/PriorityQueue/PriorityQueue.hpp>

#include <iostream>
#include <memory>
#include <utility>

namespace {

using test::expect_error;
using test::must;

void check(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

struct Element {
    int value = 0;
    static inline bool fail = false;

    Element() = default;
    explicit Element(int value) : value(value) {}
    Element(const Element& other) { *this = other; }
    Element& operator=(const Element& other) {
        if (fail && other.value == 2) throw std::runtime_error("Ошибку копирования создаёт тест");
        value = other.value;
        return *this;
    }
    bool operator<(const Element& other) const { return value < other.value; }
    bool operator>(const Element& other) const { return value > other.value; }
};

template <typename Copy>
void fail_copy(Copy copy) {
    Element::fail = true;
    bool failed = false;
    try {
        copy();
    } catch (const std::runtime_error&) {
        failed = true;
    }
    Element::fail = false;
    check(failed, "Ожидался сбой копирования");
}

void ownership() {
    const Element values[] = {Element(1), Element(2)};
    dynamic_array<Element> source(values, 2);
    dynamic_array<Element> target(1);
    must(target.set(0, Element(3)));
    expect_error(target.set(1, Element(4)), "Индекс", "Запись за концом массива");
    expect_error(target.resize(-1), "Размер", "Отрицательный размер");
    fail_copy([&] { target = source; });
    check(target.get_size() == 1 && must(target[0])->value == 3, "Массив изменился после сбоя");
    target = source;
    auto moved = std::move(target);
    check(target.get_size() == 0 && must(moved[1])->value == 2, "Перемещение массива");
    target = std::move(moved);

    linked_list<Element> list(values, 2);
    linked_list<Element> other;
    other.append(Element(3));
    fail_copy([&] { other = list; });
    check(other.get_size() == 1 && must(other.get_first())->value == 3, "Список изменился после сбоя");
    other = list;
    list = std::move(other);
    check(other.get_size() == 0 && must(list.get_last())->value == 2, "Перемещение списка");

    mutable_list_sequence<int> sequence;
    sequence.append(7);
    mutable_list_sequence<int> copy;
    copy = sequence;
    sequence.append(8);
    auto new_owner = std::move(copy);
    check(copy.get_length() == 0 && new_owner.get_length() == 1, "Копирование и перемещение последовательности");

    BinarySearchTree<Element> tree;
    BinarySearchTree<Element> backup;
    must(tree.add(Element(1)));
    must(tree.add(Element(2)));
    must(backup.add(Element(3)));
    fail_copy([&] { backup = tree; });
    check(backup.get_size() == 1 && must(backup.top())->value == 3, "Дерево изменилось после сбоя");
}

void sequences() {
    mutable_array_sequence<int> array;
    array.append(4);
    array.append(6);
    mutable_list_sequence<int> list;
    list.append(4);
    list.append(6);
    for (sequence<int>* seq : {static_cast<sequence<int>*>(&array), static_cast<sequence<int>*>(&list)}) {
        std::unique_ptr<sequence<int>> slice(must(seq->get_subsequence(0, 2)));
        std::unique_ptr<sequence<int>> empty(must(seq->get_subsequence(2, 2)));
        check(slice->get_length() == 2 && *must(slice->get_last()) == 6 && empty->get_length() == 0,
              "Одинаковые полуоткрытые срезы");
        expect_error(seq->get_subsequence(0, 3), "Диапазон", "Диапазон вне последовательности");
        std::unique_ptr<IEnumerator<int>> it(seq->get_enumerator());
        check(!it->get_current() && it->move_next() && *must(it->get_current()) == 4 &&
              it->move_next() && !it->move_next() && !it->get_current(), "Позиции итератора");
        must(seq->concat(seq));
        check(seq->get_length() == 4 && *must(seq->get_last()) == 6, "Конкатенация с собой");
    }

    int values[] = {1, 2, 3};
    immutable_array_sequence<int> immutable(values, 3);
    std::unique_ptr<sequence<int>> slice(must(immutable.get_subsequence(1, 3)));
    check(*must(slice->get_first()) == 2 && *must(slice->get_last()) == 3, "Срез неизменяемой последовательности");

    mutable_array_sequence<sequence<int>*> rows;
    auto transpose = [&](int expected) {
        std::unique_ptr<sequence<sequence<int>*>> result(must(unzipN<int>(&rows)));
        check(result->get_length() == expected, "Число столбцов");
        std::unique_ptr<IEnumerator<sequence<int>*>> it(result->get_enumerator());
        while (it->move_next()) {
            std::unique_ptr<sequence<int>> column(*must(it->get_current()));
            check(column->get_length() == 2, "Число элементов столбца");
        }
    };
    transpose(0);
    rows.append(&array);
    rows.append(&list);
    transpose(4);
    rows.append(nullptr);
    expect_error(unzipN<int>(&rows), "отсутствует", "Нулевой указатель в наборе строк");
}

void trees_and_graphs() {
    BinarySearchTree<int> tree;
    expect_error(tree.extract_top(), "пусто", "Пустое дерево");
    must(tree.add(3));
    must(tree.add(5));
    expect_error(tree.add(3), "существует", "Дубликат в дереве");
    expect_error(tree.get(7), "отсутствует", "Отсутствующее значение");
    expect_error(tree.map(+[](const int&) { return 0; }), "существует", "Коллизия при преобразовании");

    BinaryHeap<int> invalid(nullptr, 2);
    expect_error(invalid.add(1), "параметры", "Пустой указатель на массив");
    BinarySearchTree<int> invalid_tree(nullptr);
    expect_error(invalid_tree.add(1), "сравнения", "Пустой компаратор");

    PriorityQueue<int> queue(new BinaryHeapStorage<int>());
    expect_error(queue.pop(), "пуста", "Пустая очередь");
    must(queue.push(6));
    must(queue.push(2));
    check(*must(queue.top()) == 2 && must(queue.pop()) == 2, "Приоритет кучи");
    PriorityQueue<int> empty(nullptr);
    expect_error(empty.push(0), "Хранилище", "Пустое хранилище");

    BinaryTreeStorage<int> tree_storage(new BalancedTree<int>());
    must(tree_storage.add(9));
    std::unique_ptr<IPriorityQueueStorage<int>> mapped(must(tree_storage.map(+[](const int& x) { return x + 1; })));
    check(*must(mapped->top()) == 10, "Преобразование хранилища дерева");

    Dictionary<int, int> dictionary(new BinaryHeapDictionaryStorage<int, int>());
    must(dictionary.add(2, 4));
    check(*must(dictionary.get(2)) == 4, "Чтение словаря");
    expect_error(dictionary.add(2, 7), "существует", "Дубликат ключа");
    expect_error(dictionary.get(3), "отсутствует", "Отсутствующий ключ");

    DirectedGraph<int, int> graph;
    check(graph.add_vertex(1) && graph.add_vertex(2) && graph.add_edge(1, 2, 5), "Добавление ребра");
    auto order = must(graph.topological_sort());
    check(*must(order[0]) == 1 && *must(order[1]) == 2, "Топологическая сортировка");
    expect_error(graph.get_neighbors(3), "не найдена", "Отсутствующая вершина");
    UndirectedGraph<int, int> undirected;
    check(undirected.add_vertex(1) && undirected.add_edge(1, 1, 3) && !undirected.is_tree(), "Петля в графе");
}

}  // namespace

int main() {
    try {
        ownership();
        sequences();
        trees_and_graphs();
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
