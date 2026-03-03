#pragma once
#include <concepts>
#include <string_view>
#include <cstddef>
#include <meta>
#include <utility>
#include <chrono>
#include <set>

#include "strings.h"
#include "parser.h"
#include "reflection.h"

namespace utils {
    enum class data_type {
        NULL_VALUE,
        BOOL,
        CHAR,
        INT,
        DOUBLE,
        STRING,
        ENUM,
        DATE,
        TIME,
        DATETIME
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

    // Specialized for more than 2
    enum class mulary_op {
        BETWEEN,
        IN
    };

    namespace impl {
        template <typename T, bool assert_on_fail = true>
        consteval auto get_data_type() -> std::conditional_t<assert_on_fail, data_type, std::optional<data_type>> {
            if constexpr (std::same_as<T, std::nullptr_t> || std::same_as<T, std::nullopt_t>)
                return data_type::NULL_VALUE;
            else if constexpr (std::meta::has_template_arguments(^^T) && std::meta::template_of(^^T) == ^^std::optional)
                return get_data_type<typename T::value_type, assert_on_fail>();
            else if constexpr (std::meta::has_template_arguments(^^T) && std::meta::template_of(^^T) == ^^std::unique_ptr)
                return get_data_type<typename T::element_type, assert_on_fail>();
            else if constexpr (std::same_as<T, bool>)
                return data_type::BOOL;
            else if constexpr (std::same_as<T, char>)
                return data_type::CHAR;
            else if constexpr (std::integral<T>)
                return data_type::INT;
            else if constexpr (std::floating_point<T>)
                return data_type::DOUBLE;
            else if constexpr (std::convertible_to<T, std::string_view>)
                return data_type::STRING;
            else if constexpr (std::is_enum_v<T>)
                return data_type::ENUM;
            else if constexpr (std::meta::has_template_arguments(^^T) && std::meta::template_of(^^T) == ^^std::chrono::hh_mm_ss)
                return data_type::TIME;
            else if constexpr (std::same_as<T, std::chrono::year_month_day>)
                return data_type::DATE;
            else if constexpr (std::meta::has_template_arguments(^^T) && std::meta::template_of(^^T) == ^^std::chrono::time_point)
                return data_type::DATETIME;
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
                    static_assert(false, std::string("Unable to get unary op type for " ) + to_string(op));
                std::unreachable();
            } else {
                if constexpr (op == unary_op::BOOL_NEGATE) {
                    if constexpr (type == data_type::BOOL)
                        return type;
                } else if constexpr (op == unary_op::MINUS) {
                    if constexpr (type == data_type::INT || type == data_type::DOUBLE)
                        return type;
                }
                return std::nullopt;
            }
        }

        template <data_type ltype, data_type rtype, binary_op op, bool assert_on_fail = true>
        consteval auto get_binary_op_type() -> std::conditional_t<assert_on_fail, data_type, std::optional<data_type>> {
            if constexpr (assert_on_fail) {
                static constexpr auto result = get_binary_op_type<ltype, rtype, op, false>();
                if constexpr (result)
                    return *result;
                else
                    static_assert(false, std::string_view(std::define_static_string(std::string("Unable to get binary op type for ") + to_string(ltype) + " " + to_string(op) + " " + to_string(rtype))));
                std::unreachable();
                return *result;
            } else {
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
                    if constexpr (ltype == data_type::ENUM || rtype == data_type::ENUM)
                        return std::nullopt;
                    if constexpr (ltype == rtype)
                        return data_type::BOOL;
                    if constexpr (is_lhs_number && is_rhs_number)
                        return data_type::BOOL;
                } else if constexpr (op == binary_op::AND || op == binary_op::OR) {
                    if constexpr (ltype == data_type::BOOL && rtype == data_type::BOOL)
                        return data_type::BOOL;
                }
                return std::nullopt;
            }
        }

        template <bool assert_on_fail=true, mulary_op op, data_type... args> requires (sizeof...(args) > 2)
        consteval auto get_mulary_op_type() -> std::conditional_t<assert_on_fail, data_type, std::optional<data_type>> {
            if constexpr (assert_on_fail) {
                static constexpr auto result = get_mulary_op_type<false, op, args...>();
                if constexpr (result)
                    return *result;
                else
                    static_assert(false, std::string_view(std::define_static_string(std::string("Unable to get op type for ") + to_string(op) + "(" + ((to_string(args) + ", ") + ...) + ")")));
                std::unreachable();
                return *result;
            } else {
                constexpr static auto param_type = args...[0];
                if constexpr (op == mulary_op::BETWEEN) {
                    if constexpr (sizeof...(args) != 3)
                        return std::nullopt;
                    if constexpr (((param_type == args) && ...))
                        return data_type::BOOL;
                } else if constexpr (op == mulary_op::IN) {
                    if constexpr (((param_type == args) && ...))
                        return data_type::BOOL;
                }

                return std::nullopt;
            }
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

        template <typename Visitor, typename... Context>
        constexpr auto visit(const Visitor& v, Context&&... ref) const {
            return v(self(), std::forward<Context>(ref)...);
        }
    };

    template <typename T>
    struct value : expr<value<T>> {
        constexpr static auto node_data_type = impl::get_data_type<T>();
        constexpr static bool is_nullable = utils::is_nullable_v<T>;

        T value_;

        constexpr explicit value(T v) : value_(std::move(v)) {}
    };

    template <std::size_t N>
    value(const char (&)[N]) -> value<std::string>;

    template <typename T, fixed_string str_name>
    struct property : expr<property<T, str_name>> {
        constexpr static auto node_data_type = [] {
            using namespace std::string_literals;
            constexpr auto ctx = std::meta::access_context::current();
            template for (constexpr auto member: std::define_static_array(std::meta::nonstatic_data_members_of(^^T, ctx))) {
                using mem_type = std::remove_cvref_t<decltype(std::declval<T>().[: member :])>;
                if constexpr (std::string_view(std::meta::identifier_of(member)) == std::string_view(str_name)) {
                    constexpr static auto data_type = impl::get_data_type<mem_type, false>();
                    if constexpr (data_type == std::nullopt) {
                        std::string error = "The data type for the following type is not supported: "s + std::meta::identifier_of(member);
                        static_assert(false, error);
                    } else {
                        return *data_type;
                    }
                }
            }

            throw std::runtime_error("Could not find the column name!"s + std::string_view(str_name));
        }();
        constexpr static auto str_name_ = std::string_view(str_name);
    };

    template <typename T, unary_op op>
    struct unary_operation : expr<unary_operation<T, op>> {
        constexpr static auto node_data_type = impl::get_unary_op_type<T::get_node_data_type(), op>();
        static constexpr auto operation = op;
        T down_;

        constexpr explicit unary_operation(T val) : down_(std::move(val)) {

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

    template <mulary_op op, typename... Ts>
    struct mulary_operation : expr<mulary_operation<op, Ts...>> {
        constexpr static auto node_data_type = impl::get_mulary_op_type<true, op, Ts::get_node_data_type()...>();
        constexpr static auto operation = op;
        std::tuple<Ts...> values_;

        constexpr explicit mulary_operation(Ts... vals) : values_ {std::move(vals)...} {

        }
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
    constexpr auto like(const expr<L>& lhs, std::string str) requires (expr<L>::get_node_data_type() == data_type::STRING) {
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

    template <typename V, typename L, typename R>
    constexpr auto between(const expr<V>& value, const expr<L>& lhs, const expr<R>& rhs) {
        return mulary_operation<mulary_op::BETWEEN, V, L, R>(value.self(), lhs.self(), rhs.self());
    }

    template <typename V, typename... Ts>
    constexpr auto in(const expr<V>& value, const expr<Ts>&... vals) {
        return mulary_operation<mulary_op::IN, V, Ts...>(value.self(), vals.self()...);
    }

    template <typename T> requires (expr<T>::get_node_data_type() == data_type::BOOL)
    struct expr_predicate {
    private:
        template <typename derived>
        friend struct expr;

        template <typename U, fixed_string str_name, typename ValType>
        constexpr auto operator()(const property<U, str_name>&, const ValType& val) const {
            using namespace std::string_literals;
            constexpr auto ctx = std::meta::access_context::current();
            template for (constexpr auto member: std::define_static_array(std::meta::nonstatic_data_members_of(^^U, ctx))) {
                if constexpr (std::string_view(std::meta::identifier_of(member)) == std::string_view(str_name)) {
                    return this->operator()(value(val.[:member:]), val);
                }
            }
            throw std::runtime_error("Some bug occurred, member should have been found by now!"s + std::string_view(str_name));
        }

        template <typename U, typename ValType>
        constexpr auto operator()(const value<U>& v, const ValType&) const  {
            if constexpr (value<U>::node_data_type == data_type::TIME)
                return v.value_.to_duration();
            else
                return v.value_;
        }

        template <typename U, unary_op operation, typename ValType>
        constexpr auto operator()(const unary_operation<U, operation>& v, const ValType& val) const  {
            if constexpr (operation == unary_op::BOOL_NEGATE)
                return !v.down_.visit(*this, val);
            else if constexpr (operation == unary_op::MINUS)
                return -v.down_.visit(*this, val);
            else {
                static_assert(false, std::string("Invalid operation passed: ") + to_string(operation));
                std::unreachable();
            }
        }

        template <typename L, typename R, binary_op operation, typename ValType>
        constexpr auto operator()(const binary_operation<L, R, operation>& v, const ValType& val) const {
            if constexpr (operation == binary_op::PLUS)
                return v.left_.visit(*this, val) + v.right_.visit(*this, val);
            else if constexpr (operation == binary_op::MINUS)
                return v.left_.visit(*this, val) - v.right_.visit(*this, val);
            else if constexpr (operation == binary_op::MULTIPLY)
                return v.left_.visit(*this, val) * v.right_.visit(*this, val);
            else if constexpr (operation == binary_op::DIVIDE)
                return v.left_.visit(*this, val) / v.right_.visit(*this, val);
            else if constexpr (operation == binary_op::EQUALS)
                return v.left_.visit(*this, val) == v.right_.visit(*this, val);
            else if constexpr (operation == binary_op::NOT_EQUALS)
                return v.left_.visit(*this, val) != v.right_.visit(*this, val);
            else if constexpr (operation == binary_op::GREATER_THAN)
                return v.left_.visit(*this, val) > v.right_.visit(*this, val);
            else if constexpr (operation == binary_op::LESS_THAN)
                return v.left_.visit(*this, val) < v.right_.visit(*this, val);
            else if constexpr (operation == binary_op::GREATER_THAN_OR_EQUALS)
                return v.left_.visit(*this, val) >= v.right_.visit(*this, val);
            else if constexpr (operation == binary_op::LESS_THAN_OR_EQUALS)
                return v.left_.visit(*this, val) <= v.right_.visit(*this, val);
            else if constexpr (operation == binary_op::AND)
                return v.left_.visit(*this, val) && v.right_.visit(*this, val);
            else if constexpr (operation == binary_op::OR)
                return v.left_.visit(*this, val) || v.right_.visit(*this, val);
            else if constexpr (operation == binary_op::MOD)
                return v.left_.visit(*this, val) % v.right_.visit(*this, val);
            else {
                static_assert(false, std::string("Invalid operation passed: ") + to_string(operation));
                std::unreachable();
            }
        }

        template <mulary_op operation, typename ValType, typename... Ts>
        constexpr auto operator()(const mulary_operation<operation, Ts...>& v, const ValType& val) const {
            const auto& [...vals] = v.values_;
            const auto& [...visited] = std::make_tuple(vals.visit(*this, val)...);
            if constexpr (operation == mulary_op::BETWEEN)
                return visited...[0] >= visited...[1] && visited...[0] <= visited...[2];
            else if constexpr (operation == mulary_op::IN) {
                template for (constexpr auto I: utils::get_range_array<1, sizeof...(Ts)>())
                    if (visited...[0] == visited...[I])
                        return true;
                return false;
            }
            else {
                static_assert(false, std::string("Invalid operation passed: ") + to_string(operation));
                std::unreachable();
            }
        }

    public:
        const expr<T>& expression;
        // For memory safety reasons, it is intentional that expression_ is non-const
        constexpr explicit expr_predicate(expr<T>& expression_) : expression(expression_) {}

        template <typename ValType>
        constexpr bool operator()(const ValType& val) const {
            return expression.visit(*this, val);
        }
    };
}
