#pragma once
#include <meta>
#include <type_traits>

namespace utils {
    template <typename T> requires std::is_enum_v<T>
    constexpr std::string_view get_enum_name(const T& e_val) {
        template for (constexpr auto e: std::define_static_array(std::meta::enumerators_of(^^T)))
            if (e_val == [: e :]) return std::meta::identifier_of(e);
        throw std::invalid_argument("Unable to get the enum representation!");
    }

    template <typename T> requires std::is_enum_v<T>
    constexpr T get_enum(std::string_view str) {
        template for (constexpr auto e: std::define_static_array(std::meta::enumerators_of(^^T)))
            if (std::meta::identifier_of(e) == str) return [: e :];
        throw std::runtime_error(std::string("Unable to convert string to enum: ") + str);
    }
}
