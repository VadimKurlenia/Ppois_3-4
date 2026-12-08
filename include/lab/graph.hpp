#pragma once

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <map>
#include <memory>
#include <ostream>
#include <set>
#include <stdexcept>
#include <type_traits>
#include <utility>

namespace lab
{
template <class T>
class DirectedGraph
{
  public:
    using value_type = T;
    using size_type = std::size_t;
    using edge_type = std::pair<T, T>;

    // Значение вершины служит ключом. Его изменение на месте нарушило бы порядок поиска.
    using reference = const T &;
    using const_reference = const T &;
    using pointer = const T *;
    using const_pointer = const T *;

  private:
    using List = std::set<edge_type>;
    using Rows = std::map<T, List>;
    using Row = typename Rows::const_iterator;
    using Arc = typename List::const_iterator;
    Rows rows_;

    Row require_vertex(const T &v) const
    {
        auto found = rows_.find(v);
        
        if (found == rows_.end())
            throw std::out_of_range("Вершина отсутствует");
        
        return found;
    }

    enum class Walk { vertices, edges, incident, adjacent };
  public:
    template <Walk mode>
    class Cursor
    {
        friend class DirectedGraph;
        static constexpr bool yields_vertex = mode == Walk::vertices || mode == Walk::adjacent;
        const DirectedGraph *owner_ = nullptr;
        Row row_{}, stop_{}, anchor_{};
        Arc arc_{};
        // row_ выбирает список исходящих рёбер, arc_ — ребро внутри этого списка.
        // stop_ для соседей стоит сразу за выбранной строкой, для полного обхода — за графом.
        Cursor(const DirectedGraph *owner, Row row, Row stop, Row anchor)
            : owner_(owner), row_(row), stop_(stop), anchor_(anchor) {
            if constexpr (mode != Walk::vertices) {
                if (row_ != stop_)
                    arc_ = row_->second.begin();
                seek_forward();
            }
        }
        bool accepts() const {
            if constexpr (mode == Walk::incident)
                return row_ == anchor_ || arc_->second == anchor_->first;
            return true;
        }
        void seek_forward() {
            while (row_ != stop_) {
                while (arc_ != row_->second.end()) {
                    if (accepts())
                        return;
                    ++arc_;
                }
                ++row_;
                if (row_ != stop_)
                    arc_ = row_->second.begin();
            }
        }

      public:
        using iterator_category = std::bidirectional_iterator_tag;
        using iterator_concept = std::bidirectional_iterator_tag;
        using difference_type = std::ptrdiff_t;
        using value_type = std::conditional_t<yields_vertex, T, edge_type>;
        using reference = const value_type &;
        using pointer = const value_type *;
        Cursor() = default;

        reference operator*() const
        {
            if constexpr (mode == Walk::vertices)
                return row_->first;
            else if constexpr (mode == Walk::adjacent)
                return arc_->second;
            else
                return *arc_;
        }
        pointer operator->() const { return std::addressof(**this); }
        Cursor &operator++() {
            if constexpr (mode == Walk::vertices)
                ++row_;
            else {
                ++arc_;
                seek_forward();
            }
            return *this;
        }
        Cursor operator++(int) {
            auto old = *this;
            ++*this;
            return old;
        }
        Cursor &operator--()
        {
            if constexpr (mode == Walk::vertices)
                --row_;
            else
            {
                // Из end() сначала попадаем в конец последнего списка. Пустые строки
                // пропускаем. Как у STL, --begin() и --end() пустого диапазона недопустимы.
                do {
                    while (row_ == stop_ || arc_ == row_->second.begin())
                    {
                        --row_;
                        arc_ = row_->second.end();
                    }
                    --arc_;
                } while (!accepts());
            }
            return *this;
        }

        Cursor operator--(int)
        {
            auto old = *this;
            --*this;
            return old;
        }

        friend bool operator==(const Cursor &a, const Cursor &b)
        {
            if (a.owner_ != b.owner_)
                return false;
            if (!a.owner_)
                return true;
            if (a.anchor_ != b.anchor_ || a.row_ != b.row_)
                return false;
            if constexpr (mode == Walk::vertices)
                return true;
            else
                return a.row_ == a.stop_ || a.arc_ == b.arc_;
        }
    };
    using iterator = Cursor<Walk::vertices>;
    using const_iterator = iterator;
    using edge_iterator = Cursor<Walk::edges>;
    using incident_iterator = Cursor<Walk::incident>;
    using adjacent_iterator = Cursor<Walk::adjacent>;

    template <class It> class Range {
        It first_, last_;

      public:
        Range(It begin, It end) : first_(begin), last_(end) {}
        It begin() const { return first_; }
        It end() const { return last_; }
        It cbegin() const { return first_; }
        It cend() const { return last_; }
        auto rbegin() const { return std::make_reverse_iterator(last_); }
        auto rend() const { return std::make_reverse_iterator(first_); }
        auto crbegin() const { return rbegin(); }
        auto crend() const { return rend(); }
    };

    DirectedGraph() = default;
    DirectedGraph(const DirectedGraph &) = default;
    DirectedGraph &operator=(const DirectedGraph &) = default;
    ~DirectedGraph() = default;

    bool empty() const
    {
        return rows_.empty();
    }

    void clear()
    {
        rows_.clear();
    }

    size_type vertex_count() const
    {
        return rows_.size();
    }

    size_type edge_count() const
    {
        size_type total = 0;
        
        for (const auto &entry : rows_)
            total += entry.second.size();

        return total;
    }

    bool has_vertex(const T &v) const
    {
        return rows_.contains(v);
    }

    bool has_edge(const T &from, const T &to) const
    {
        auto row = rows_.find(from);
        return row != rows_.end() && row->second.contains({from, to});
    }

    void add_vertex(const T &v)
    {
        if (!rows_.try_emplace(v).second)
            throw std::invalid_argument("Вершина уже существует");
    }

    void add_edge(const T &from, const T &to)
    {
        require_vertex(to);
        auto row = rows_.find(from);

        if (row == rows_.end())
            throw std::out_of_range("Начальная вершина отсутствует");
        if (!row->second.emplace(from, to).second)
            throw std::invalid_argument("Ребро уже существует");
    }

    void remove_edge(const T &from, const T &to)
    {
        auto row = rows_.find(from);
        
        if (row == rows_.end() || !row->second.erase({from, to}))
            throw std::out_of_range("Ребро отсутствует");
    }

    void remove_vertex(const T &v)
    {
        auto victim = require_vertex(v);

        // v может ссылаться на ключ самого графа. Удаляем его строку последней.
        for (auto &[source, outgoing] : rows_)
            outgoing.erase({source, victim->first});
        
        rows_.erase(victim); // Здесь уничтожаются и все оставшиеся исходящие рёбра.
    }

    iterator begin() const
    {
        return {this, rows_.begin(), rows_.end(), rows_.end()};
    }

    iterator end() const
    {
        return {this, rows_.end(), rows_.end(), rows_.end()};
    }
    
    const_iterator cbegin() const
    {
        return begin();
    }
    
    const_iterator cend() const
    {
        return end();
    }
    
    auto rbegin() const
    {
        return std::make_reverse_iterator(end());
    }

    auto rend() const
    {
        return std::make_reverse_iterator(begin());
    }

    auto crbegin() const
    {
        return rbegin();
    }

    auto crend() const
    {
        return rend();
    }

    Range<edge_iterator> edges() const
    {
        auto last = rows_.end();
        return {{this, rows_.begin(), last, last}, {this, last, last, last}};
    }

    Range<incident_iterator> incident(const T &v) const
    {
        auto row = require_vertex(v), last = rows_.end();
        return {{this, rows_.begin(), last, row}, {this, last, last, row}};
    }

    Range<adjacent_iterator> adjacent(const T &v) const
    {
        auto row = require_vertex(v), stop = std::next(row);
        return {{this, row, stop, row}, {this, stop, stop, row}};
    }

    size_type out_degree(const T &v) const
    {
        return require_vertex(v)->second.size();
    }

    size_type in_degree(const T &v) const
    {
        require_vertex(v);
        
        size_type count = 0;
        for (const auto &e : edges())
            if (e.second == v)
                ++count;
        return count;
    }

    size_type degree(const T &v) const
    {
        return in_degree(v) + out_degree(v);
    }

    size_type edge_degree(const T &from, const T &to) const
    {
        if (!has_edge(from, to))
            throw std::out_of_range("Ребро отсутствует");
        
        size_type count = 0;
        
        for (const auto &[a, b] : edges())
        {
            if (a == from && b == to)
                continue;
            if (a == from || a == to || b == from || b == to)
                ++count;
        }

        return count;
    }

    void erase(iterator pos)
    {
        if (pos.owner_ != this || pos == end())
            throw std::invalid_argument("Неверный итератор вершины");

        remove_vertex(*pos);
    }

    void erase(edge_iterator pos)
    {
        if (pos.owner_ != this || pos == edges().end())
            throw std::invalid_argument("Неверный итератор ребра");
        remove_edge(pos->first, pos->second);
    }

    // Упорядоченность строк и списков даёт один и тот же порядок сравнения
    // независимо от того, в какой последовательности пользователь добавлял вершины.
    friend bool operator==(const DirectedGraph &a, const DirectedGraph &b)
    {
        return a.rows_ == b.rows_;
    }

    friend bool operator<(const DirectedGraph &a, const DirectedGraph &b)
    {
        return a.rows_ < b.rows_;
    }

    friend bool operator!=(const DirectedGraph &a, const DirectedGraph &b) { return !(a == b); }
    friend bool operator>(const DirectedGraph &a, const DirectedGraph &b) { return b < a; }
    friend bool operator<=(const DirectedGraph &a, const DirectedGraph &b) { return !(b < a); }
    friend bool operator>=(const DirectedGraph &a, const DirectedGraph &b) { return !(a < b); }

    friend std::ostream &operator<<(std::ostream &out, const DirectedGraph &g)
    {
        std::for_each(g.begin(), g.end(), [&](const T &v)
        {
            out << v << ":";
            auto neighbors = g.adjacent(v);
            std::for_each(neighbors.begin(), neighbors.end(), [&](const T &w) { out << ' ' << w; });
            out << '\n';
        });

        return out;
    }
};
}