#pragma once
#include <type_traits>
#include <optional>
#include <memory>

namespace utils::impl {
    template <typename T>
    struct unwrap_optional {
        using type = T;
        static constexpr bool is_optional = false;
    };

    template <typename T>
    struct unwrap_optional<std::optional<T>> {
        using type = T;
        static constexpr bool is_optional = true;
    };

    template <typename T>
    struct unwrap_unique_ptr {
        using type = T;
        static constexpr bool is_unique_ptr = false;
    };

    template <typename T>
    struct unwrap_unique_ptr<std::unique_ptr<T>> {
        using type = T;
        static constexpr bool is_unique_ptr = true;
    };

    template <typename T>
    struct underlying_type {
        using type = T;
    };

    template <typename T>
    struct underlying_type<std::optional<T>> {
        using type = T;
    };

    template <typename T>
    struct underlying_type<std::unique_ptr<T>> {
        using type = T;
    };
}

namespace utils {
    template <typename T>
    concept is_optional_v = impl::unwrap_optional<T>::is_optional;

    template <typename T>
    concept is_unique_ptr_v = impl::unwrap_unique_ptr<T>::is_unique_ptr;

    template <typename T>
    concept is_nullable_v = is_optional_v<T> || is_unique_ptr_v<T> || std::same_as<T, std::nullopt_t> || std::same_as<T, std::nullptr_t>;

    template <typename T>
    using underlying_type_t = typename impl::underlying_type<T>::type;
}
