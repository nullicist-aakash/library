#include "include.h"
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

    static_assert(get_db_data_type<std::uint8_t>() == db_data_type::INTEGER);
    static_assert(get_db_data_type<std::int8_t>() == db_data_type::INTEGER);
    static_assert(get_db_data_type<std::uint16_t>() == db_data_type::INTEGER);
    static_assert(get_db_data_type<std::int16_t>() == db_data_type::INTEGER);
    static_assert(get_db_data_type<std::uint32_t>() == db_data_type::INTEGER);
    static_assert(get_db_data_type<std::int32_t>() == db_data_type::INTEGER);
    static_assert(get_db_data_type<std::uint64_t>() == db_data_type::INTEGER);
    static_assert(get_db_data_type<std::int64_t>() == db_data_type::INTEGER);
    static_assert(get_db_data_type<float>() == db_data_type::FLOAT);
    static_assert(get_db_data_type<double>() == db_data_type::FLOAT);
    static_assert(get_db_data_type<std::string>() == db_data_type::TEXT);
    static_assert(get_db_data_type<std::string_view>() == db_data_type::TEXT);
    static_assert(get_db_data_type<char*>() == db_data_type::TEXT);
    static_assert(get_db_data_type<std::optional<double>>() == db_data_type::FLOAT);
    static_assert(get_db_data_type<std::unique_ptr<double>>() == db_data_type::FLOAT);
    static_assert(get_db_data_type<std::shared_ptr<double>, false>() == std::nullopt);
    static_assert(get_db_data_type<std::chrono::hh_mm_ss<std::chrono::seconds>>() == db_data_type::TIME);
    static_assert(get_db_data_type<std::chrono::hh_mm_ss<std::chrono::hours>>() == db_data_type::TIME);
    static_assert(get_db_data_type<std::chrono::hh_mm_ss<std::chrono::minutes>>() == db_data_type::TIME);
    static_assert(get_db_data_type<std::chrono::year_month_day>() == db_data_type::DATE);
    static_assert(get_db_data_type<std::chrono::time_point<std::chrono::system_clock>>() == db_data_type::DATETIME);
    static_assert(get_db_data_type<std::chrono::time_point<std::chrono::steady_clock>>() == db_data_type::DATETIME);

    static_assert(!is_db_table_node<non_db_table>);
    static_assert(!is_db_table_node<potential_db_table>);
    static_assert(is_db_table_node<valid_db_table>);

    static_assert(get_col_info<db_col_type::ALL, valid_db_table>().size() == 3);
    static_assert(get_col_info<db_col_type::KEY, valid_db_table>().size() == 1);
    static_assert(get_col_info<db_col_type::NON_KEY, valid_db_table>().size() == 2);

    static_assert(serialize(1) == 1);
    static_assert(serialize(ENUM::VAL1) == "VAL1");
    static_assert(serialize(std::chrono::hh_mm_ss<std::chrono::seconds>()).to_duration() == std::chrono::hh_mm_ss<std::chrono::seconds>().to_duration());
    static_assert(serialize(std::chrono::hh_mm_ss(1h + 5s)).to_duration() == std::chrono::hh_mm_ss(1h + 5s).to_duration());
    static_assert(serialize(std::chrono::hh_mm_ss(18h + 12min + 5s)).to_duration() == std::chrono::hh_mm_ss(18h + 12min + 5s).to_duration());
    static_assert(serialize(2011y / 1 / 1) == 2011y / 1 / 1);
    static_assert(serialize(std::chrono::time_point<std::chrono::steady_clock>(101s)) == std::chrono::time_point<std::chrono::steady_clock>(101s));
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
}
