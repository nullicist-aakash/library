#define SPDLOG_ACTIVE_LEVEL SPDLOG_LEVEL_DEBUG
#include <iostream>
#include <print>
#include "io/include.h"
#include "utils/include.h"
#include <spdlog/spdlog.h>
using namespace utils;
using namespace io_utils::impl;
using namespace io_utils;
using namespace std::chrono_literals;

enum class Sex {
    Male,
    Female
};

struct [[=db_attrs<db_attr::TABLE, db_attr::INDEX_COLUMN_NAME_AS_ID>{}]] Person {
    [[=db_key{}]]
    int index;
    Sex sex;
    std::string user_id;
    std::string first_name;
    std::string last_name;
    std::string email;
    std::string phone;
    std::string date_of_birth;
    std::string job_title;
};

struct [[=db_attrs<db_attr::TABLE, db_attr::INDEX_COLUMN_NAME_AS_ID>{}]] Person2 {
    [[=db_key{}]]
    int index;
    std::chrono::time_point<std::chrono::system_clock> tp;
    std::optional<std::chrono::hh_mm_ss<std::chrono::seconds>> hhmmss;
    std::chrono::year_month_day day;
};

template <> struct std::formatter<Sex> : utils::universal_formatter { };
template <> struct std::formatter<Person> : utils::universal_formatter { };
template <> struct std::formatter<Person2> : utils::universal_formatter { };

int main() {
    spdlog::set_pattern("[%T] [%^%l%$] [%s:%!#%#] %v");
    spdlog::set_level(spdlog::level::debug);
    std::ranges::copy(
        read_csv<Person>("/root/CLionProjects/library/storage/people-500000.csv") | std::views::take(1000),
        io_utils::csv_writer<Person>(std::filesystem::path("/root/CLionProjects/library/storage/output.csv"), io_utils::csv_write_scheme::APPEND_TO_EXISTING_FILE)
    );
}
