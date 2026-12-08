#include "lab/graph.hpp"
#include "lab/menu.hpp"
#include "lab/sorts.hpp"
#include <algorithm>
#include <array>
#include <concepts>
#include <functional>
#include <iostream>
#include <iterator>
#include <limits>
#include <memory>
#include <random>
#include <ranges>
#include <sstream>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace {
void check(bool pass, const char *condition, int line) {
    if (!pass)
        throw std::runtime_error("Строка " + std::to_string(line) + ": " + condition);
}
#define CHECK(...) check((__VA_ARGS__), #__VA_ARGS__, __LINE__)
template <class E, class F> void throws(F action) {
    try {
        action();
    } catch (const E &) {
        return;
    }
    throw std::runtime_error("Ожидаемое исключение отсутствует");
}
using Graph = lab::DirectedGraph<int>;
using Edge = Graph::edge_type;
template <class It> auto collect(It first, It last) {
    return std::vector<typename std::iterator_traits<It>::value_type>(first, last);
}
void sorts() {
    std::mt19937 rng(17);
    for (unsigned size = 0; size < 65; ++size) {
        std::vector<int> input(size);
        for (auto &v : input)
            v = static_cast<int>(rng() % 31) - 15;
        auto expected = input, other = input;
        std::stable_sort(expected.begin(), expected.end());
        lab::insertion_sort(input);
        lab::counting_sort(other);
        CHECK(input == expected && other == expected);
    }
    int a[]{1, 3, 2};
    lab::insertion_sort(a, std::greater<>{});
    CHECK(std::ranges::equal(a, std::array{3, 2, 1}));
    lab::counting_sort(a);
    CHECK(std::ranges::equal(a, std::array{1, 2, 3}));
    // Перемещаемый объект без конструктора по умолчанию заставляет обе сортировки
    // действительно сохранять объекты целиком, включая полезные данные с одинаковым ключом.
    for (bool insertion : {true, false}) {
        auto p = [](int k, int id) { return std::make_unique<std::pair<int, int>>(k, id); };
        std::vector<decltype(p(0, 0))> rows;
        rows.push_back(p(1, 10));
        rows.push_back(p(-1, 11));
        rows.push_back(p(1, 12));
        if (insertion)
            lab::insertion_sort(rows, [](auto &a, auto &b) { return a->first < b->first; });
        else
            lab::counting_sort(rows, [](auto &x) { return x->first; });
        CHECK(rows[0]->second == 11 && rows[1]->second == 10 && rows[2]->second == 12);
    }
    auto hi = std::numeric_limits<long long>::max(), lo = std::numeric_limits<long long>::min();
    std::array extreme{hi, lo};
    throws<std::length_error>([&] { lab::counting_sort(extreme); });
    CHECK(extreme[0] == hi && extreme[1] == lo);
    std::array near{lo + 1, lo};
    lab::counting_sort(near, std::identity{}, 2);
    CHECK(near[0] == lo);
    auto u = std::numeric_limits<unsigned long long>::max();
    std::array top{u, u - 1};
    lab::counting_sort(top);
    CHECK(top[0] == u - 1);
    std::string words[]{"яя", "а", "да"};
    lab::counting_sort(words, [](const auto &s) { return s.size(); });
    CHECK(words[0] == "а" && words[1] == "яя");
}
void graph() {
    Graph g;
    CHECK(g.empty() && !g.vertex_count() && !g.edge_count());
    for (int v : {3, 1, 2, 4})
        g.add_vertex(v);
    for (auto [a, b] : std::vector<Edge>{{1, 2}, {2, 1}, {2, 2}, {3, 2}, {3, 4}})
        g.add_edge(a, b);
    CHECK(g.vertex_count() == 4 && g.edge_count() == 5 && g.has_vertex(3) && !g.has_vertex(9));
    CHECK(g.has_edge(3, 4) && !g.has_edge(4, 3) && !g.has_edge(9, 1));
    CHECK(g.in_degree(2) == 3 && g.out_degree(2) == 2 && g.degree(2) == 5);
    CHECK(g.edge_degree(1, 2) == 3 && g.edge_degree(2, 2) == 3 && g.edge_degree(3, 4) == 1);
    Graph copy = g, assigned;
    assigned = g;
    assigned = assigned;
    CHECK(copy == g && assigned == g && !(copy != g) && copy >= g && copy <= g);
    copy.add_vertex(5);
    CHECK(copy > g && g < copy && g != copy && !g.has_vertex(5));
    Graph reordered;
    for (int v : {4, 2, 3, 1})
        reordered.add_vertex(v);
    for (auto [a, b] : std::vector<Edge>{{3, 4}, {3, 2}, {2, 2}, {2, 1}, {1, 2}})
        reordered.add_edge(a, b);
    CHECK(reordered == g);
    std::ostringstream out;
    out << g;
    CHECK(out.str() == "1: 2\n2: 1 2\n3: 2 4\n4:\n");
    throws<std::invalid_argument>([&] { g.add_vertex(1); });
    throws<std::invalid_argument>([&] { g.add_edge(1, 2); });
    throws<std::out_of_range>([&] { g.add_edge(9, 2); });
    throws<std::out_of_range>([&] { g.add_edge(2, 9); });
    throws<std::out_of_range>([&] { g.degree(99); });
    throws<std::out_of_range>([&] { g.edge_degree(1, 1); });
    throws<std::out_of_range>([&] { g.remove_edge(1, 1); });
    throws<std::out_of_range>([&] { g.remove_vertex(99); });
    g.remove_edge(1, 2);
    CHECK(!g.has_edge(1, 2));
    g.remove_vertex(2);
    CHECK(g.edge_count() == 1 && g.has_edge(3, 4));
    assigned.clear();
    CHECK(assigned.empty() && assigned.edges().begin() == assigned.edges().end());
    lab::DirectedGraph<std::string> cities;
    cities.add_vertex("Minsk");
    cities.add_vertex("Brest");
    cities.add_edge("Minsk", "Brest");
    CHECK(cities.adjacent("Minsk").begin()->size() == 5);
}
template <class Range, class V> void traversal(const Range &r, V expected) {
    using It = decltype(r.begin());
    static_assert(std::bidirectional_iterator<It>);
    static_assert(std::is_const_v<std::remove_reference_t<std::iter_reference_t<It>>>);
    CHECK(collect(r.begin(), r.end()) == expected);
    CHECK(collect(r.cbegin(), r.cend()) == expected);
    std::reverse(expected.begin(), expected.end());
    CHECK(collect(r.crbegin(), r.crend()) == expected && collect(r.rbegin(), r.rend()) == expected);
    if (!expected.empty()) {
        auto it = r.end();
        auto end = it--;
        CHECK(end == r.end() && *it == expected.front());
        CHECK(it.operator->() == std::addressof(*it));
        CHECK(*it++ == expected.front() && it == end);
    }
}
void iterators() {
    Graph g;
    for (int v : {0, 1, 2, 3, 4, 5})
        g.add_vertex(v);
    std::vector<Edge> edges{{1, 2}, {1, 3}, {3, 1}, {3, 3}, {3, 4}};
    for (auto [a, b] : edges)
        g.add_edge(a, b);
    const auto &c = g;
    traversal(c, std::vector{0, 1, 2, 3, 4, 5});
    traversal(c.edges(), edges);
    for (int v : c) {
        std::vector<Edge> touches;
        std::vector<int> next;
        for (auto e : edges) {
            if (e.first == v || e.second == v)
                touches.push_back(e);
            if (e.first == v)
                next.push_back(e.second);
        }
        traversal(c.incident(v), touches);
        traversal(c.adjacent(v), next);
    }
    Graph other = g;
    CHECK(Graph::iterator{} == Graph::iterator{} && g.begin() != other.begin());
    CHECK(g.incident(1).end() != g.incident(3).end());
    throws<std::invalid_argument>([&] { g.erase(other.begin()); });
    throws<std::invalid_argument>([&] { g.erase(g.end()); });
    throws<std::invalid_argument>([&] { g.erase(other.edges().begin()); });
    throws<std::invalid_argument>([&] { g.erase(g.edges().end()); });
    g.erase(g.edges().begin());
    CHECK(!g.has_edge(1, 2));
    g.erase(std::next(g.begin()));
    CHECK(!g.has_vertex(1) && g.edge_count() == 2);
    // Аргумент ссылается на значение, хранимое в удаляемой дуге.
    g.remove_vertex(*g.adjacent(3).begin());
    CHECK(!g.has_vertex(3) && g.edge_count() == 0);
}
void menu() {
    std::istringstream input("1 3 -2 1\n2 5 5 -7\n3\n4 1\n4 2\n5 1 2\n8\n9 1\n10 1 2\n7 1 2\n6 "
                             "1\n11\n8\n4 q\n4 4 extra\n1 2 q\n99\n0\n");
    std::ostringstream result;
    lab::menu(input, result);
    auto s = result.str();
    for (auto expected :
         {"Результат: -2 1 3", "Результат: -7 5 5", "Вставки (массив): Лев(5) Ира(8) Аня(8)",
          "Подсчёт (vector): Лев(5) Ира(8) Аня(8)", "Вершин: 2, дуг: 1", "1: 2",
          "Вход: 0, выход: 1", "Инцидентные дуги: 1->2", "Степень дуги: 0", "Вершин: 0, дуг: 0",
          "Ожидалось целое число", "Лишние аргументы", "Неизвестная команда"})
        CHECK(s.find(expected) != std::string::npos);
    std::istringstream eof("4 3\n8");
    std::ostringstream out;
    lab::menu(eof, out);
    CHECK(out.str().find("Вершин: 1") != std::string::npos);
}
} // namespace
int main() {
    struct TestSuite {
        const char *name;
        void (*run)();
    };
    constexpr std::array suites{
        TestSuite{"sorts", sorts},
        TestSuite{"graph", graph},
        TestSuite{"iterators", iterators},
        TestSuite{"menu", menu},
    };

    int failures = 0;
    for (const auto &suite : suites) {
        try {
            suite.run();
            std::cout << "[PASS] " << suite.name << '\n';
        } catch (const std::exception &e) {
            std::cerr << "[FAIL] " << suite.name << ": " << e.what() << '\n';
            ++failures;
        } catch (...) {
            std::cerr << "[FAIL] " << suite.name << ": unknown exception\n";
            ++failures;
        }
    }
    std::cout << "Suites: " << suites.size() << ", failed: " << failures << '\n';
    return failures == 0 ? 0 : 1;
}
