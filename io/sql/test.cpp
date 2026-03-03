#include "include.h"
#include "../../utils/expression_tree.h"
#include <memory>

using namespace io_utils;
using namespace impl;
#include <string_view>

using namespace std::string_view_literals;
using namespace std::chrono_literals;

namespace {
    enum class ENUM {
        VAL1,
        VAL2
    };

    struct [[=db_table{}]] non_db_table {
        [[=db_attrs<db_attr::KEY>{}]]
        std::shared_ptr<int> sp;
    };

    struct [[=db_table{}]] potential_db_table {
        [[=db_key{}]]
        std::unique_ptr<int> up1;   // error

        [[=db_key{}]]
        int x;

        std::unique_ptr<int> up2;
    };

    struct [[=db_table{}]] valid_db_table {
        [[=db_key{}]]
        int x{};
        ENUM en{};
        std::unique_ptr<int> up{};
    };

    static_assert(!is_db_table_node<non_db_table>);
    static_assert(!is_db_table_node<potential_db_table>);
    static_assert(is_db_table_node<valid_db_table>);

    static_assert(get_col_info<db_col_type::ALL, valid_db_table>().size() == 3);
    static_assert(get_col_info<db_col_type::KEY, valid_db_table>().size() == 1);
    static_assert(get_col_info<db_col_type::NON_KEY, valid_db_table>().size() == 2);
}

namespace {
    static_assert([] {
        constexpr std::string_view create_table_string = std::define_static_string(get_create_table_if_exists_command<valid_db_table>("table_name_here"));
        static_assert(create_table_string == R"(CREATE TABLE IF NOT EXISTS table_name_here (
	x INTEGER NOT NULL,
	en TEXT NOT NULL CHECK(en IN ('VAL1', 'VAL2')),
	up INTEGER,
	PRIMARY KEY (x)
);)"sv, create_table_string);
        return true;
    }());

    static_assert([] {
        constexpr std::string_view insert_statement = std::define_static_string(get_insert_statement<valid_db_table>("table_name_here"));
        static_assert(insert_statement == "INSERT INTO table_name_here (x, en, up) VALUES (?, ?, ?);"sv, insert_statement);
        return true;
    }());

    static_assert([] {
        constexpr std::string_view statement = std::define_static_string(get_upsert_statement<valid_db_table>("table_name_here"));
        static_assert(statement == "INSERT INTO table_name_here (x, en, up) VALUES (?, ?, ?) ON CONFLICT(x) DO UPDATE SET en = excluded.en, up = excluded.up;"sv, statement);
        return true;
     }());

    static_assert([] {
        constexpr std::string_view query_specific = std::define_static_string(get_broad_query_statement<valid_db_table, query_statement_type::SELECT>("table_name_here"));
        constexpr std::string_view query_all = std::define_static_string(get_broad_query_statement<valid_db_table, query_statement_type::SELECT, true>("table_name_here"));
        constexpr std::string_view delete_specific = std::define_static_string(get_broad_query_statement<valid_db_table, query_statement_type::DELETE>("table_name_here"));
        constexpr std::string_view delete_all = std::define_static_string(get_broad_query_statement<valid_db_table, query_statement_type::DELETE, true>("table_name_here"));

        static_assert(query_specific == "SELECT * FROM table_name_here WHERE x = ? ORDER BY x;"sv, query_specific);
        static_assert(query_all == "SELECT * FROM table_name_here ORDER BY x;"sv, query_all);
        static_assert(delete_specific == "DELETE FROM table_name_here WHERE x = ?;"sv, delete_specific);
        static_assert(delete_all == "DELETE FROM table_name_here;"sv, delete_all);
        return true;
     }());

    constexpr auto validate = [](const auto& expr, const std::string& expected, const auto&... vals) {
        const auto result = expr.visit(sql_builder{});
        if (result != expected)
            throw std::runtime_error(result);
        const auto& parsed_values = expr.visit(value_extractor{});
        if constexpr (std::tuple_size_v<std::remove_cvref_t<decltype(parsed_values)>> != sizeof...(vals))
            throw std::runtime_error("Different number of values were returned!");
        template for (constexpr auto I: utils::get_range_array<sizeof...(vals)>()) {
            if (std::get<I>(parsed_values) != vals...[I])
                return false;
        }
        return true;
    };
    static_assert(validate(!(utils::value(1) != utils::value(nullptr)), "(? IS NULL)", 1));
    static_assert(validate(utils::value(1) == utils::value(nullptr), "(? IS NULL)", 1));
    static_assert(validate(!(utils::value(1) == utils::value(nullptr)), "(? IS NOT NULL)", 1));
    static_assert(validate(utils::value(1) != utils::value(nullptr), "(? IS NOT NULL)", 1));

    static_assert(validate(!(utils::value(1) == utils::value(2)), "(? <> ?)", 1, 2));
    static_assert(validate(utils::value(1) != utils::value(2), "(? <> ?)", 1, 2));
    static_assert(validate(!(utils::value(1) != utils::value(2)), "(? == ?)", 1, 2));
    static_assert(validate(utils::value(1) == utils::value(2), "(? == ?)", 1, 2));

    static_assert(validate(utils::like(utils::value("abcd"), "abcd"), "(? LIKE ?)", "abcd", "abcd"));
    static_assert(validate(!utils::like(utils::value("abcd"), "abcd"), "(? NOT LIKE ?)", "abcd", "abcd"));
    static_assert(validate(utils::between(utils::value("abcd"), utils::value("abcd"), utils::value("abcd")), "(? BETWEEN ? AND ?)", "abcd", "abcd", "abcd"));
    static_assert(validate(!utils::between(utils::value(1), utils::value(2) + utils::value(2), utils::value(2)), "(? NOT BETWEEN (? + ?) AND ?)", 1, 2, 2, 2));
    static_assert(validate(utils::in(utils::value(1), utils::value(2), utils::value(3), utils::value(4)), "(? IN (?, ?, ?))", 1, 2, 3, 4));
    static_assert(validate(!utils::in(utils::value(1), utils::value(2), utils::value(3), utils::value(4)), "(? NOT IN (?, ?, ?))", 1, 2, 3, 4));
}
