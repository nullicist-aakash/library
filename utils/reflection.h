#pragma once
#include <array>

namespace utils {
    template <std::size_t start, std::size_t end>
    consteval auto get_range_array() -> std::array<std::size_t, end - start> {
        std::array<std::size_t, end - start> indices;
        for (std::size_t i = start; i < end; ++i)
            indices[i - start] = i;
        return indices;
    }

    template <std::size_t N>
    consteval auto get_range_array() -> std::array<std::size_t, N> {
        return get_range_array<0, N>();
    }
}
