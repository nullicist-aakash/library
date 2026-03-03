#include "expression_tree.h"

using namespace std::string_view_literals;
using namespace std::chrono_literals;
using namespace utils;
using namespace utils::impl;

namespace {

    static_assert(get_data_type<std::uint8_t>() == data_type::INT);
    static_assert(get_data_type<std::int8_t>() == data_type::INT);
    static_assert(get_data_type<std::uint16_t>() == data_type::INT);
    static_assert(get_data_type<std::int16_t>() == data_type::INT);
    static_assert(get_data_type<std::uint32_t>() == data_type::INT);
    static_assert(get_data_type<std::int32_t>() == data_type::INT);
    static_assert(get_data_type<std::uint64_t>() == data_type::INT);
    static_assert(get_data_type<std::int64_t>() == data_type::INT);
    static_assert(get_data_type<float>() == data_type::DOUBLE);
    static_assert(get_data_type<double>() == data_type::DOUBLE);
    static_assert(get_data_type<std::string>() == data_type::STRING);
    static_assert(get_data_type<std::string_view>() == data_type::STRING);
    static_assert(get_data_type<char*>() == data_type::STRING);
    static_assert(get_data_type<std::optional<double>>() == data_type::DOUBLE);
    static_assert(get_data_type<std::unique_ptr<double>>() == data_type::DOUBLE);
    static_assert(get_data_type<std::shared_ptr<double>, false>() == std::nullopt);
    static_assert(get_data_type<std::chrono::hh_mm_ss<std::chrono::seconds>>() == data_type::TIME);
    static_assert(get_data_type<std::chrono::hh_mm_ss<std::chrono::hours>>() == data_type::TIME);
    static_assert(get_data_type<std::chrono::hh_mm_ss<std::chrono::minutes>>() == data_type::TIME);
    static_assert(get_data_type<std::chrono::year_month_day>() == data_type::DATE);
    static_assert(get_data_type<std::chrono::time_point<std::chrono::system_clock>>() == data_type::DATETIME);
    static_assert(get_data_type<std::chrono::time_point<std::chrono::steady_clock>>() == data_type::DATETIME);

    enum class Gender {
        Male,
        Female,
        Hizda
    };

    struct ABCD {
        int id;
        Gender gender;
    };

    struct Date {
        std::chrono::time_point<std::chrono::steady_clock> tp;
        std::chrono::hh_mm_ss<std::chrono::seconds> hhmmss;
        std::chrono::year_month_day day;
    };

    template <fixed_string str>
    using ABCDColumn = property<ABCD, str>;

    template <fixed_string str>
    using DateColumn = property<Date, str>;

    static_assert([] {
        std::vector values = {
            ABCD{1, Gender::Male},
            ABCD{2, Gender::Female},
            ABCD{3, Gender::Hizda},
            ABCD{4, Gender::Male},
            ABCD{5, Gender::Female},
            ABCD{6, Gender::Hizda}
        };
        auto expression  = ABCDColumn<"gender">() == value(Gender::Male);
        auto predicate = expr_predicate{expression};
        std::vector<int> output;
        for (auto &x: values)
            if (predicate(x))
                output.push_back(x.id);

        return output.size() == 2 && output[0] == 1 && output[1] == 4;
    }());

    static_assert([] {
        std::vector values = {
            Date{std::chrono::time_point<std::chrono::steady_clock>(0s), std::chrono::hh_mm_ss(18h + 12min + 0s), 2010y / 1 / 1},
            Date{std::chrono::time_point<std::chrono::steady_clock>(5s), std::chrono::hh_mm_ss(18h + 12min + 5s), 2015y / 1 / 1},
            Date{std::chrono::time_point<std::chrono::steady_clock>(2s), std::chrono::hh_mm_ss(18h + 12min + 2s), 2012y / 1 / 1},
            Date{std::chrono::time_point<std::chrono::steady_clock>(7s), std::chrono::hh_mm_ss(18h + 12min + 7s), 2017y / 1 / 1}
        };
        auto below_expression = (DateColumn<"tp">() <= value(std::chrono::time_point<std::chrono::steady_clock>(3s))) && (DateColumn<"hhmmss">() <= value(std::chrono::hh_mm_ss(18h + 12min + 3s))) && (DateColumn<"day">() <= value(2013y / 1 / 1));
        auto above_expression = (DateColumn<"tp">() >= value(std::chrono::time_point<std::chrono::steady_clock>(3s))) && (DateColumn<"hhmmss">() >= value(std::chrono::hh_mm_ss(18h + 12min + 3s))) && (DateColumn<"day">() >= value(2013y / 1 / 1));

        int below_count = 0, above_count = 0;
        for (auto &x: values) {
            if (expr_predicate{below_expression}(x))
                ++below_count;
            if (expr_predicate{above_expression}(x))
                ++above_count;
        }

        return above_count == 2 && below_count == 2;
    }());

    static_assert([] {
        auto predicate1 = between(value(1), value(0), value(3));
        if (!expr_predicate{predicate1}(nullptr))
            return false;
        auto predicate2 = between(value(7), value(0), value(3));
        if (expr_predicate{predicate2}(nullptr))
            return false;
        return true;
    }());

    static_assert([] {
        auto predicate1 = in(value(1), value(0), value(3), value(1));
        if (!expr_predicate{predicate1}(nullptr))
            return false;
        auto predicate2 = in(value(7), value(0), value(3), value(1));
        if (expr_predicate{predicate2}(nullptr))
            return false;
        return true;
    }());
}
