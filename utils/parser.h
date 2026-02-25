#pragma once
#include <string_view>
#include <concepts>
#include <type_traits>
#include <limits>
#include <optional>
#include <memory>
#include <meta>
#include <format>

#include "concepts.h"
#include "enums.h"

namespace utils::impl {
    template <typename T>
    constexpr T pow10(int exp) {
        T result = T(1);

        if (exp > 0) {
            for (int i = 0; i < exp; ++i)
                result *= T(10);
        } else if (exp < 0) {
            for (int i = 0; i < -exp; ++i)
                result /= T(10);
        }

        return result;
    }
}

namespace utils {
    template <typename T>
    struct parse_result {
        T value;
        std::string_view remaining;
    };

    template <std::integral T> requires (!std::same_as<T, bool>)
    constexpr parse_result<T> parse(std::string_view sv) {
        using Unsigned = std::make_unsigned_t<T>;

        std::size_t i = 0;
        bool negative = false;

        // Handle sign
        if constexpr (std::is_signed_v<T>) {
            if (i < sv.size() && (sv[i] == '-' || sv[i] == '+')) {
                negative = (sv[i] == '-');
                ++i;
            }
        }

        Unsigned value = 0;

        while (i < sv.size() && sv[i] >= '0' && sv[i] <= '9') {
            auto digit = static_cast<Unsigned>(sv[i] - '0');
            value = static_cast<Unsigned>(value * 10 + digit);
            ++i;
        }

        T final_value = 0;

        if constexpr (std::is_signed_v<T>) {
            if (negative) {
                final_value = static_cast<T>(-static_cast<std::make_signed_t<Unsigned>>(value));
            } else {
                final_value = static_cast<T>(value);
            }
        } else {
            final_value = static_cast<T>(value);
        }

        return { final_value, sv.substr(i) };
    }

    template <std::floating_point T>
    constexpr parse_result<T> parse(std::string_view sv) {
        static_assert(std::is_floating_point_v<T>,
                          "T must be float, double, or long double");

        std::size_t i = 0;
        bool negative = false;

        // ---- sign ----
        if (i < sv.size() && (sv[i] == '-' || sv[i] == '+')) {
            negative = (sv[i] == '-');
            ++i;
        }

        T integer_part = 0;

        // ---- integer digits ----
        while (i < sv.size() && sv[i] >= '0' && sv[i] <= '9') {
            integer_part = integer_part * 10 + T(sv[i] - '0');
            ++i;
        }

        T fraction_part = 0;
        T divisor = 1;

        // ---- fractional part ----
        if (i < sv.size() && sv[i] == '.') {
            ++i;

            while (i < sv.size() && sv[i] >= '0' && sv[i] <= '9') {
                fraction_part = fraction_part * 10 + T(sv[i] - '0');
                divisor *= 10;
                ++i;
            }
        }

        T value = integer_part + (fraction_part / divisor);

        // ---- exponent ----
        if (i < sv.size() && (sv[i] == 'e' || sv[i] == 'E')) {
            ++i;

            bool exp_negative = false;
            if (i < sv.size() && (sv[i] == '-' || sv[i] == '+')) {
                exp_negative = (sv[i] == '-');
                ++i;
            }

            int exponent = 0;
            while (i < sv.size() && sv[i] >= '0' && sv[i] <= '9') {
                exponent = exponent * 10 + (sv[i] - '0');
                ++i;
            }

            if (exp_negative)
                exponent = -exponent;

            value *= impl::pow10<T>(exponent);
        }

        if (negative)
            value = -value;

        return { value, sv.substr(i) };
    }

    template <typename T> requires std::same_as<T, bool>
    constexpr parse_result<T> parse(std::string_view sv) {
        if (sv.starts_with("1"))
            return { true, sv.substr(1) };
        if (sv.starts_with("0"))
            return { false, sv.substr(1) };
        if (sv.starts_with("true") || sv.starts_with("True"))
            return { true, sv.substr(4) };
        if (sv.starts_with("false") || sv.starts_with("False"))
            return { false, sv.substr(5) };
        return { false, sv };
    }

    template <typename T> requires std::is_enum_v<T>
    constexpr parse_result<T> parse(std::string_view sv) {
        template for (constexpr auto e : std::define_static_array(std::meta::enumerators_of(^^T))) {
            std::string_view s = std::meta::identifier_of(e);
            if (sv.starts_with(s)) {
                return { [:e:], sv.substr(s.size()) };
            }
        }

        return { T{}, sv };
    }

    template <typename T> requires std::same_as<std::string, T>
    constexpr parse_result<T> parse(std::string_view sv) {
        return { std::string(sv), sv.substr(sv.size()) };
    }

    template <is_optional_v T>
    constexpr parse_result<T> parse(std::string_view sv) {
        if (sv.starts_with("null"))
            return { std::nullopt, sv.substr(4) };

        using underlying_type = impl::unwrap_optional<T>::type;
        auto [res, s] = parse<underlying_type>(sv);
        if (s == sv)
            return { std::nullopt, s };
        return { std::make_optional<underlying_type>(res), s };
    }

    template <is_unique_ptr_v T>
    constexpr parse_result<T> parse(std::string_view sv) {
        if (sv.starts_with("null"))
            return { nullptr, sv.substr(4) };

        using underlying_type = impl::unwrap_unique_ptr<T>::type;
        auto [res, s] = parse<underlying_type>(sv);
        if (s == sv)
            return { nullptr, s };
        parse_result<T> x;
        x.value = std::make_unique<underlying_type>(std::move(res));
        x.remaining = s;
        return x;
    }

    template <typename T>
    concept string_parsable = std::integral<T> || std::floating_point<T> || std::same_as<T, bool> || std::same_as<std::string, T> || std::is_enum_v<T> || is_optional_v<T> || is_unique_ptr_v<T>;

    template <typename T, bool upper_case=false> requires (std::same_as<T, bool>)
    constexpr std::string to_string(T value) {
        if constexpr (upper_case) {
            if (value)
                return "TRUE";
            return "FALSE";
        }
        if (value)
            return "true";
        return "false";
    }

    template <std::integral T> requires (!std::same_as<T, bool>)
    constexpr std::string to_string(T value) {
        auto count_digits = [](T n) {
            std::size_t count = 0;
            do {
                ++count;
                n /= 10;
            } while (n != 0);
            return count;
        };

        const auto digits = count_digits(value) + (value < 0);
        std::array<char, 32> buffer{}; // max enough
        auto index = digits - 1;

        T temp = value < 0 ? -value : value;
        do {
            buffer[index--] = static_cast<char>('0' + (temp % 10));
            temp /= 10;
        } while (temp != 0);

        if (value < 0)
            buffer[0] = '-';

        return std::string(buffer.begin(), buffer.begin() + digits);
    }

    template <std::floating_point T>
    constexpr std::string to_string(T value) {
        if consteval {
            static_assert(false, "Compile time floating conversion is not supported");
        }
        return std::to_string(value);
    }

    template <typename T> requires (std::is_enum_v<T>)
    constexpr std::string to_string(T value) {
        return std::string(utils::get_enum_name(value));
    }
}
