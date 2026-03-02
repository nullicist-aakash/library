#define SPDLOG_ACTIVE_LEVEL SPDLOG_LEVEL_DEBUG
#include <iostream>
#include <print>
#include "io/include.h"
#include "utils/include.h"
#include <spdlog/spdlog.h>

using namespace io_utils::impl;
using namespace io_utils;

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

template <> struct std::formatter<Sex> : utils::universal_formatter { };
template <> struct std::formatter<Person> : utils::universal_formatter { };
template <> struct fmt::formatter<Sex> : utils::universal_formatter { };
template <> struct fmt::formatter<Person> : utils::universal_formatter { };
template <utils::fixed_string str>
using Column = utils::property<Person, str>;

using namespace utils;

struct Person2 {
    int index;
    Sex sex;
};

int main() {
    spdlog::set_pattern("[%T] [%^%l%$] [%s:%!#%#] %v");
    spdlog::set_level(spdlog::level::debug);

    auto sqlite = io_utils::sqlite_store<Person>("/root/CLionProjects/library/storage/sola.sqlite", "person_table");
    sqlite.clear();
    sqlite.insert(read_csv<Person>("/root/CLionProjects/library/storage/people-500000.csv"));

    for (const auto& val: sqlite.read())
        std::println("{}", val);
}
