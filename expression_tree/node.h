#pragma once
#include <concepts>
#include <string_view>
#include <cstddef>
#include <meta>
#include <utility>

#include "../utils/include.h"

namespace expression_tree {
    enum class data_type {
        NULL_VALUE,
        BOOL,
        CHAR,
        INT,
        DOUBLE,
        STRING
    };

    enum class unary_op {
        BOOL_NEGATE,
        MINUS
    };

    enum class binary_op {
        PLUS,
        MINUS,
        MULTIPLY,
        DIVIDE,
        MOD,
        LIKE,
        EQUALS,
        NOT_EQUALS,
        GREATER_THAN,
        GREATER_THAN_OR_EQUALS,
        LESS_THAN,
        LESS_THAN_OR_EQUALS,
        AND,
        OR
    };

    namespace impl {
        template <typename T, bool assert_on_fail = true>
        consteval auto get_data_type() -> std::conditional_t<assert_on_fail, data_type, std::optional<data_type>> {
            if constexpr (std::same_as<T, std::nullptr_t>)
                return data_type::NULL_VALUE;
            else if constexpr (std::same_as<T, bool>)
                return data_type::BOOL;
            else if constexpr (std::same_as<T, char>)
                return data_type::CHAR;
            else if constexpr (std::integral<T>)
                return data_type::INT;
            else if constexpr (std::floating_point<T>)
                return data_type::DOUBLE;
            else if constexpr (std::is_enum_v<T> || std::convertible_to<T, std::string_view>)
                return data_type::STRING;
            else if constexpr (assert_on_fail) {
                static_assert(false, std::string("Unsupported type ") + std::string(std::meta::display_string_of(^^T)));
                std::unreachable();
            } else
                return std::nullopt;
        }

        template <data_type type, unary_op op, bool assert_on_fail = true>
        consteval auto get_unary_op_type() -> std::conditional_t<assert_on_fail, data_type, std::optional<data_type>> {
            if constexpr (assert_on_fail) {
                static constexpr auto result = get_unary_op_type<type, op, false>();
                if constexpr (result)
                    return *result;
                else
                    static_assert(false, std::string("Unable to get unary op type for " ) + utils::to_string(op));
                std::unreachable();
            }

            if constexpr (op == unary_op::BOOL_NEGATE) {
                if constexpr (type == data_type::BOOL)
                    return type;
            } else if constexpr (op == unary_op::MINUS) {
                if constexpr (type == data_type::INT || type == data_type::DOUBLE)
                    return type;
            }
            return std::nullopt;
        }

        template <data_type ltype, data_type rtype, binary_op op, bool assert_on_fail = true>
        consteval auto get_binary_op_type() -> std::conditional_t<assert_on_fail, data_type, std::optional<data_type>> {
            if constexpr (assert_on_fail) {
                static constexpr auto result = get_binary_op_type<ltype, rtype, op, false>();
                if constexpr (result)
                    return *result;
                else
                    static_assert(false, std::string_view(std::define_static_string(std::string("Unable to get unary op type for ") + utils::to_string(ltype) + " " + utils::to_string(op) + " " + utils::to_string(rtype))));
                std::unreachable();
                return *result;
            }

            static constexpr auto is_lhs_number = ltype == data_type::INT || ltype == data_type::DOUBLE;
            static constexpr auto is_rhs_number = rtype == data_type::INT || rtype == data_type::DOUBLE;

            if constexpr (op == binary_op::PLUS || op == binary_op::MINUS || op == binary_op::MULTIPLY || op == binary_op::DIVIDE || op == binary_op::MOD) {
                if constexpr (is_lhs_number && is_rhs_number) {
                    if constexpr (ltype == data_type::INT && rtype == data_type::INT)
                        return data_type::INT;
                    else
                        return data_type::DOUBLE;
                }
            } else if constexpr (op == binary_op::LIKE) {
                if constexpr (ltype == data_type::STRING && rtype == data_type::STRING)
                    return data_type::BOOL;
            } else if constexpr (op == binary_op::EQUALS || op == binary_op::NOT_EQUALS) {
                if constexpr ((is_lhs_number && is_rhs_number) || (ltype == rtype) || rtype == data_type::NULL_VALUE)
                    return data_type::BOOL;
            } else if constexpr (op == binary_op::GREATER_THAN || op == binary_op::LESS_THAN || op == binary_op::GREATER_THAN_OR_EQUALS || op == binary_op::LESS_THAN_OR_EQUALS) {
                if constexpr (ltype == data_type::NULL_VALUE || rtype == data_type::NULL_VALUE)
                    return std::nullopt;
                if constexpr (ltype == data_type::BOOL || rtype == data_type::BOOL)
                    return std::nullopt;
                if constexpr (ltype == rtype)
                    return data_type::BOOL;
                if constexpr (is_lhs_number && is_rhs_number)
                    return data_type::BOOL;
            } else if constexpr (op == binary_op::AND || op == binary_op::OR) {
                if constexpr (ltype == data_type::BOOL && rtype == data_type::BOOL)
                    return data_type::BOOL;
            } else return std::nullopt;
            std::unreachable();
        }
    }

    template <typename derived>
    struct expr {
        [[nodiscard]] constexpr const derived& self() const {
            return static_cast<const derived&>(*this);
        }

        [[nodiscard]] static consteval data_type get_node_data_type() {
            return derived::node_data_type;
        }

        [[nodiscard]] static consteval auto get_operation()
        {
            return derived::operation;
        }

        template <typename Visitor>
        constexpr auto visit(const Visitor& v) const {
            return v(self());
        }
    };

    template <typename T>
    struct value : expr<value<T>> {
        constexpr static auto node_data_type = impl::get_data_type<T>();

        std::conditional_t<std::is_enum_v<T>, std::string, T> value_;

        constexpr explicit value(T v) : value_(std::move(v)) {}
        constexpr explicit value(T v) requires std::is_enum_v<T> : value_(utils::to_string(v)) {}
    };

    template <std::size_t N>
    value(const char (&)[N]) -> value<std::string>;

    template <typename T, unary_op op>
    struct unary_operation : expr<unary_operation<T, op>> {
        constexpr static auto node_data_type = impl::get_unary_op_type<T::get_node_data_type(), op>();
        static constexpr auto operation = op;
        T down_;

        constexpr explicit unary_operation(T val) : down_(val) {

        }
    };

    template <typename L, typename R, binary_op op>
    struct binary_operation : expr<binary_operation<L, R, op>> {
        constexpr static auto node_data_type = impl::get_binary_op_type<L::get_node_data_type(), R::get_node_data_type(), op>();
        constexpr static auto operation = op;
        L left_;
        R right_;

        constexpr explicit binary_operation(L l, R r) : left_(std::move(l)), right_(std::move(r)) {}
    };

    template <typename T>
    constexpr auto operator!(const expr<T>& l) {
        return unary_operation<T, unary_op::BOOL_NEGATE>(l.self());
    }

    template <typename T>
    constexpr auto operator-(const expr<T>& l) {
        return unary_operation<T, unary_op::MINUS>(l.self());
    }

    template <typename L, typename R>
    constexpr auto operator+(const expr<L>& lhs, const expr<R>& rhs) {
        return binary_operation<L, R, binary_op::PLUS>(lhs.self(), rhs.self());
    }

    template <typename L, typename R>
    constexpr auto operator-(const expr<L>& lhs, const expr<R>& rhs) {
        return binary_operation<L, R, binary_op::MINUS>(lhs.self(), rhs.self());
    }

    template <typename L, typename R>
    constexpr auto operator*(const expr<L>& lhs, const expr<R>& rhs) {
        return binary_operation<L, R, binary_op::MULTIPLY>(lhs.self(), rhs.self());
    }

    template <typename L, typename R>
    constexpr auto operator/(const expr<L>& lhs, const expr<R>& rhs) {
        return binary_operation<L, R, binary_op::DIVIDE>(lhs.self(), rhs.self());
    }

    template <typename L, typename R>
    constexpr auto operator%(const expr<L>& lhs, const expr<R>& rhs) {
        return binary_operation<L, R, binary_op::MOD>(lhs.self(), rhs.self());
    }

    template <typename L>
    constexpr auto like(const expr<L>& lhs, std::string str) {
        return binary_operation<L, value<std::string>, binary_op::LIKE>(lhs.self(), value(std::move(str)));
    }

    template <typename L, typename R>
    constexpr auto operator==(const expr<L>& lhs, const expr<R>& rhs) {
        return binary_operation<L, R, binary_op::EQUALS>(lhs.self(), rhs.self());
    }

    template <typename L, typename R>
    constexpr auto operator!=(const expr<L>& lhs, const expr<R>& rhs) {
        return binary_operation<L, R, binary_op::NOT_EQUALS>(lhs.self(), rhs.self());
    }

    template <typename L, typename R>
    constexpr auto operator<(const expr<L>& lhs, const expr<R>& rhs) {
        return binary_operation<L, R, binary_op::LESS_THAN>(lhs.self(), rhs.self());
    }

    template <typename L, typename R>
    constexpr auto operator<=(const expr<L>& lhs, const expr<R>& rhs) {
        return binary_operation<L, R, binary_op::LESS_THAN_OR_EQUALS>(lhs.self(), rhs.self());
    }

    template <typename L, typename R>
    constexpr auto operator>(const expr<L>& lhs, const expr<R>& rhs) {
        return binary_operation<L, R, binary_op::GREATER_THAN>(lhs.self(), rhs.self());
    }

    template <typename L, typename R>
    constexpr auto operator>=(const expr<L>& lhs, const expr<R>& rhs) {
        return binary_operation<L, R, binary_op::GREATER_THAN_OR_EQUALS>(lhs.self(), rhs.self());
    }

    template <typename L, typename R>
    constexpr auto operator&&(const expr<L>& lhs, const expr<R>& rhs) {
        return binary_operation<L, R, binary_op::AND>(lhs.self(), rhs.self());
    }

    template <typename L, typename R>
    constexpr auto operator||(const expr<L>& lhs, const expr<R>& rhs) {
        return binary_operation<L, R, binary_op::OR>(lhs.self(), rhs.self());
    }
}
