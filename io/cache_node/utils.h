#pragma once
#include <compare>
#include <concepts>

namespace io_utils::impl {

    template <typename T>
    concept is_ordered_message = std::three_way_comparable<T, std::strong_ordering>;
}
