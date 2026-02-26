#include "expression_tree.h"

using namespace std::string_view_literals;
using namespace utils;

namespace {
    enum class Gender {
        Male,
        Female,
        Hizda
    };

    struct ABCD {
        int id;
        Gender gender;
    };

    template <fixed_string str>
    using Column = property<ABCD, str>;

    static_assert([] {
        std::vector values = {
            ABCD{1, Gender::Male},
            ABCD{2, Gender::Female},
            ABCD{3, Gender::Hizda},
            ABCD{4, Gender::Male},
            ABCD{5, Gender::Female},
            ABCD{6, Gender::Hizda}
        };
        auto expression  = Column<"gender">() == value("Male");
        auto predicate = expr_predicate{expression};
        std::vector<int> output;
        for (auto &x: values)
            if (predicate(x))
                output.push_back(x.id);

        return output.size() == 2 && output[0] == 1 && output[1] == 4;
    }());
}
