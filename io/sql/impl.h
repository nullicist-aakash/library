#pragma once
#include <algorithm>
#include <set>
#include <utility>
#include <string>
#include <vector>
#include <meta>
#include <chrono>

#include "../../utils/include.h"

namespace io_utils {
    enum class db_attr {
        TABLE,
        KEY,
        INDEX_COLUMN_NAME_AS_ID
    };

    template <db_attr... vals>
    struct db_attrs {
        static_assert([] {
            template for (constexpr auto I: utils::get_range_array<sizeof...(vals)>())
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-but-set-variable"
                template for (constexpr auto J: utils::get_range_array<I + 1, sizeof...(vals)>())
#pragma GCC diagnostic pop
                    if (vals...[I] == vals...[J])
                        return false;
            return true;
        }(), "Found repeating attributes in the header!");
    };

    using db_table = db_attrs<db_attr::TABLE>;
    using db_key = db_attrs<db_attr::KEY>;
}

namespace io_utils::impl {
    // Enums/structs
    enum class db_col_type {
        KEY,
        NON_KEY,
        ALL
    };

    enum class db_data_type {
        INTEGER,
        FLOAT,
        TEXT,
        DATE,
        TIME,
        DATETIME
    };

    struct db_col_info {
        db_data_type data_type;
        bool is_null;
        std::string_view col_name;
        std::vector<std::string_view> valid_values; // For enum or constraints
        std::vector<db_attr> col_modifiers;
    };

    consteval std::vector<db_attr> get_member_attributes(std::meta::info member) {
        std::vector<db_attr> res;
        std::vector<std::meta::info> target_args;
        for (auto a : std::meta::annotations_of(member))
            if (std::meta::template_of(std::meta::type_of(a)) == ^^db_attrs)
                target_args = std::meta::template_arguments_of(std::meta::type_of(a));
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wshadow"
        template for (constexpr auto enum_member: std::define_static_array(std::meta::enumerators_of(^^db_attr))) {
            for (auto target: target_args) {
                if (target == std::meta::reflect_constant([:enum_member:]))
                    res.push_back([:enum_member:]);
            }
        }
#pragma GCC diagnostic pop
        return res;
    }

    // Helpers
    template <db_col_type col_type>
    consteval bool is_col_type(std::meta::info member) {
        if constexpr (col_type == db_col_type::ALL)
            return true;

        const auto member_attributes = get_member_attributes(member);
        return col_type == (std::ranges::any_of(member_attributes, [](const auto& x) {
            return x == db_attr::KEY;
        }) ? db_col_type::KEY : db_col_type::NON_KEY);
    }

    template <db_col_type col_type, typename T>
    consteval std::vector<std::meta::info> get_cols() {
        constexpr auto ctx = std::meta::access_context::current();
        std::vector<std::meta::info> types;
        template for (constexpr auto member: std::define_static_array(std::meta::nonstatic_data_members_of(^^T, ctx)))
            if (is_col_type<col_type>(member))
                types.push_back(member);
        return types;
    }

    template <typename T, bool assert_on_error = true>
    consteval auto get_db_data_type() -> std::conditional_t<assert_on_error, db_data_type, std::optional<db_data_type>> {
        if constexpr (std::is_integral_v<T>)
            return db_data_type::INTEGER;
        else if constexpr (std::convertible_to<T, std::string_view> || std::is_enum_v<T>)
            return db_data_type::TEXT;
        else if constexpr (std::floating_point<T>)
            return db_data_type::FLOAT;
        else if constexpr (utils::is_optional_v<T>)
            return get_db_data_type<typename T::value_type>();
        else if constexpr (utils::is_unique_ptr_v<T>)
            return get_db_data_type<typename T::element_type>();
        else if constexpr (std::meta::has_template_arguments(^^T) && std::meta::template_of(^^T) == ^^std::chrono::hh_mm_ss)
            return db_data_type::TIME;
        else if constexpr (std::same_as<T, std::chrono::year_month_day>)
            return db_data_type::DATE;
        else if constexpr (std::meta::has_template_arguments(^^T) && std::meta::template_of(^^T) == ^^std::chrono::time_point)
            return db_data_type::DATETIME;
        else if constexpr (assert_on_error) {
            constexpr std::string_view error = std::define_static_string("Type not supported: " + std::string(std::meta::display_string_of(^^T)));
            static_assert(false, error);
            std::unreachable();
        } else {
            return std::nullopt;
        }
    }

    template <typename T>
    concept is_type_marked_with_db_table = [] {
        return std::ranges::any_of(get_member_attributes(^^T), [](const auto& x) {
            return x == db_attr::TABLE;
        });
    }();

    template <typename T, bool assert_on_error = true>
    consteval bool are_members_valid() {
        static constexpr auto members = std::define_static_array(get_cols<db_col_type::ALL, T>());
        template for (constexpr auto I: utils::get_range_array<members.size()>()) {
            using mem_type = std::remove_cvref_t<decltype(std::declval<T>().[: members[I] :])>;
            if (get_db_data_type<mem_type, false>() == std::nullopt) {
                if constexpr (assert_on_error)
                    static_assert(false, "Key can't be nullable!");
                return false;
            }

            if constexpr (is_col_type<db_col_type::KEY>(members[I]) && utils::is_nullable_v<mem_type>) {
                if constexpr (assert_on_error)
                    static_assert(false, "Key can't be nullable!");
                return false;
            }
        }
        return true;
    }

    template <typename T>
    concept is_db_table_node = std::is_default_constructible_v<T> && is_type_marked_with_db_table<T> && !get_cols<db_col_type::KEY, T>().empty() && are_members_valid<T, false>();

    template <db_col_type col_type, is_db_table_node T>
    constexpr auto get_col_info() {
        static constexpr auto members = std::define_static_array(get_cols<col_type, T>());
        std::array<db_col_info, members.size()> values;
        template for (constexpr auto I: utils::get_range_array<members.size()>()) {
            using mem_type = std::remove_cvref_t<decltype(std::declval<T>().[: members[I] :])>;
            values[I] = db_col_info {
                .data_type = get_db_data_type<mem_type>(),
                .is_null = utils::is_nullable_v<mem_type>,
                .col_name = std::meta::identifier_of(members[I]),
                .valid_values = {},
                .col_modifiers = get_member_attributes(members[I])
            };

            if constexpr (std::is_enum_v<mem_type>)
                template for (constexpr auto e: std::define_static_array(std::meta::enumerators_of(^^mem_type)))
                    values[I].valid_values.push_back(std::meta::identifier_of(e));
        }

        return values;
    }

    template <db_col_type col_type, is_db_table_node T>
    constexpr auto get_cols(const T& val) {
        static constexpr auto members = std::define_static_array(get_cols<col_type, T>());
        static constexpr auto [...Is] = utils::get_range_array<members.size()>();
        return std::make_tuple(val.[: members[Is] :]...);
    }

    template <typename T> requires (!utils::is_nullable_v<T>)
    constexpr auto serialize(const T& obj) {
        constexpr static auto col_type = get_db_data_type<T>();
        if constexpr (col_type == db_data_type::INTEGER || col_type == db_data_type::FLOAT || col_type == db_data_type::DATE || col_type == db_data_type::TIME || col_type == db_data_type::DATETIME)
            return obj;
        else if constexpr (col_type == db_data_type::TEXT && std::convertible_to<T, std::string_view>)
            return std::string(std::string_view(obj));
        else if constexpr (col_type == db_data_type::TEXT && std::is_enum_v<T>)
            return utils::get_enum_name(obj);
        else {
            constexpr std::string_view error = std::define_static_string("Type not supported: " + std::string(std::meta::display_string_of(^^T)));
            static_assert(false, error);
            std::unreachable();
        }
    }

    template <is_db_table_node T>
    struct db_node_comparator {
        constexpr bool operator()(const T& lhs, const T& rhs) const {
            const auto& [...lhs_key] = get_cols<db_col_type::KEY, T>(lhs);
            const auto& [...rhs_key] = get_cols<db_col_type::KEY, T>(rhs);
            template for (constexpr auto I: utils::get_range_array<sizeof...(lhs_key)>())
                if (lhs_key...[I] < rhs_key...[I])
                    return true;
                else if (lhs_key...[I] > rhs_key...[I])
                    return false;
            return false;
        }
    };
}
