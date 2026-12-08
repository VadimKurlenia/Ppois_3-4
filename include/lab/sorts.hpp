#pragma once
#include <algorithm>
#include <concepts>
#include <cstdint>
#include <functional>
#include <iterator>
#include <optional>
#include <ranges>
#include <stdexcept>
#include <type_traits>
#include <vector>

namespace lab
{
// "R" - тип переданного диапазона.
// Диапазон может быть обычным массивом, "vector" или другим двунаправленным контейнером.
template <std::ranges::bidirectional_range R, class Compare = std::less<>>
void insertion_sort(R &range, Compare before = {})
{
    auto first = std::ranges::begin(range);
    
    if (first == std::ranges::end(range))
        return;

    for (auto current = std::next(first); current != std::ranges::end(range); ++current)
    {
        // Слева уже отсортированный префикс. Сохраняем элемент, чтобы сдвиги его не затёрли.
        std::ranges::range_value_t<R> saved(std::ranges::iter_move(current));
        auto hole = current;
        
        while (hole != first)
        {
            auto previous = std::prev(hole);
            
            if (!std::invoke(before, saved, *previous))
                break; // Равные элементы сохраняют порядок.
            
            *hole = std::ranges::iter_move(previous);
            hole = previous;
        }

        *hole = std::move(saved);
    }
}

// "R" - тип контейнера или массива.
// "std::ranges::forward_range" - требует возможность многократно проходить диапазон вперёд.
template <std::ranges::forward_range R, class Key = std::identity>
void counting_sort(R &range, Key key = {}, std::size_t max_buckets = 1'000'000)
{
    using Value = std::ranges::range_value_t<R>;
    
    // Определяет, какой тип возвращает функция получения ключа.
    using Integer = std::remove_cvref_t<std::invoke_result_t<Key &, std::ranges::range_reference_t<R>>>;
    
    // Проверка.
    static_assert(std::integral<Integer>, "Counting sort requires an integral key");
    
    auto first = std::ranges::begin(range);
    
    if (first == std::ranges::end(range))
        return;
    
    Integer low = std::invoke(key, *first), high = low;
    std::size_t size = 0;

    for (auto &&item : range)
    {
        Integer k = std::invoke(key, item);
        low = std::min(low, k);
        high = std::max(high, k);
        ++size;
    }

    // Даже INT_MAX - INT_MIN не помещается в int. Беззнаковая разность по модулю
    // даёт точное расстояние между упорядоченными целыми ключами того же типа.
    auto offset = [low](Integer k)
    {
        return static_cast<std::uintmax_t>(k) - static_cast<std::uintmax_t>(low);
    };

    auto span = offset(high);

    if (span >= max_buckets)
        throw std::length_error("Слишком широкий диапазон ключей для counting sort");
    
    std::vector<std::size_t> next(static_cast<std::size_t>(span) + 1);
    
    for (auto &&item : range)
        ++next[offset(std::invoke(key, item))];
    
        
    // Частоты [2, 0, 1] превращаются в начальные позиции групп [0, 2, 2].
    std::size_t start = 0;
    
    for (auto &count : next)
    {
        auto frequency = count;
        count = start;
        start += frequency;
    }

    // optional позволяет выделить места, даже если у Value нет конструктора по умолчанию.
    std::vector<std::optional<Value>> sorted(size);

    for (auto it = first; it != std::ranges::end(range); ++it)
    {
        auto slot = next[offset(std::invoke(key, *it))]++;
        sorted[slot].emplace(std::ranges::iter_move(it)); // Слева направо: равные ключи устойчивы.
    }

    for (auto &item : sorted)
    {
        *first = std::move(*item);
        ++first;
    }
}
}