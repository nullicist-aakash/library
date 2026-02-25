#include <print>
#include "io/include.h"
#include "utils/include.h"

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
template <utils::fixed_string str>
using Column = db_expr_node<Person, str>;

#include "expression_tree/node.h"
#include "io/sql/impl.h"

using namespace expression_tree;

int main() {
    auto sqlite = io_utils::sqlite_store<Person>("/root/CLionProjects/library/storage/sola.sqlite", "person_table");
    for (auto& entry: sqlite) {
        std::println("{}", entry);
    }

    auto _ = (Column<"index">() % value(3) != value(nullptr)) && Column<"sex">() == value("Male");
    for (auto it = sqlite.query(_); it != sqlite.end(); ++it)
        std::println("{}", *it);
    return 0;
}
