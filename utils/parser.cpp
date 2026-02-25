#include "parser.h"
#include <cstdint>
#include <cmath>
#include <limits>

using namespace utils;

namespace {
    enum class X {
        ABC,
        DEF
    };

    template <std::floating_point T>
    constexpr bool floats_equal(T a, T b)
    {
        return std::fabs(a - b) < std::numeric_limits<T>::epsilon();
    }
}

static_assert([] {
    constexpr auto r = parse<int>("123abc");
    return r.value == 123 && r.remaining == "abc";
}());

static_assert([] {
    constexpr auto r = parse<int>("456");
    return r.value == 456 && r.remaining.empty();
}());

static_assert([] {
    constexpr auto r = parse<int>("-789xyz");
    return r.value == -789 && r.remaining == "xyz";
}());

static_assert([] {
    constexpr auto r = parse<int>("+42!");
    return r.value == 42 && r.remaining == "!";
}());

static_assert([] {
    constexpr auto r = parse<int>("0end");
    return r.value == 0 && r.remaining == "end";
}());

static_assert([] {
    constexpr auto r = parse<int>("000123x");
    return r.value == 123 && r.remaining == "x";
}());

static_assert([] {
    constexpr auto r = parse<int>("12a34");
    return r.value == 12 && r.remaining == "a34";
}());

static_assert([] {
    constexpr auto r = parse<int>("");
    return r.value == 0 && r.remaining == "";
}());

static_assert([] {
    constexpr auto r = parse<int>("-");
    return r.value == 0 && r.remaining == "";
}());

static_assert([] {
    constexpr auto r = parse<unsigned>("123abc");
    return r.value == 123u && r.remaining == "abc";
}());

static_assert([] {
    constexpr auto r = parse<unsigned>("-123");
    return r.value == 0u && r.remaining == "-123";
}());

static_assert([] {
    constexpr auto r =
        parse<std::uint64_t>("1844674407370955161X");
    return r.value == 1844674407370955161ULL && r.remaining == "X";
}());

static_assert([] {
    constexpr auto r = parse<std::int8_t>("12z");
    return r.value == 12 && r.remaining == "z";
}());

static_assert([] {
    constexpr auto r = parse<int>(" 123");
    return r.value == 0 && r.remaining == " 123";
}());

static_assert([] {
    constexpr auto r = parse<int>("7x");
    return r.value == 7 && r.remaining == "x";
}());

static_assert([] {
    constexpr auto r = parse<double>("123.5abc");
    return floats_equal(r.value, 123.5) && r.remaining == "abc";
}());

static_assert([] {
    constexpr auto r = parse<double>("-42.25X");
    return floats_equal(r.value, -42.25) && r.remaining == "X";
}());

static_assert([] {
    constexpr auto r = parse<double>("10e2!");
    return floats_equal(r.value, 1000.0) && r.remaining == "!";
}());

static_assert([] {
    constexpr auto r = parse<double>("1.5e2x");
    return floats_equal(r.value, 150.0) && r.remaining == "x";
}());

static_assert([] {
    constexpr auto r = parse<double>("1.5e-2z");
    return floats_equal(r.value, 0.015) && r.remaining == "z";
}());

static_assert([] {
    constexpr auto r = parse<double>("0.001");
    return floats_equal(r.value, 0.001) && r.remaining.empty();
}());

static_assert([] {
    constexpr auto r = parse<float>("3.25f");
    return floats_equal(r.value, 3.25f) && r.remaining == "f";
}());

static_assert([] {
    constexpr auto r = parse<double>(".5X");
    return floats_equal(r.value, 0.5) && r.remaining == "X";
}());

static_assert([] {
    constexpr auto r = parse<double>("5.");
    return floats_equal(r.value, 5.0) && r.remaining.empty();
}());

static_assert([] {
    constexpr auto r = parse<bool>("1");
    return r.value && r.remaining.empty();
}());

static_assert([] {
    constexpr auto r = parse<bool>("True");
    return r.value && r.remaining.empty();
}());

static_assert([] {
    constexpr auto r = parse<bool>("true");
    return r.value && r.remaining.empty();
}());

static_assert([] {
    constexpr auto r = parse<bool>("0");
    return !r.value && r.remaining.empty();
}());

static_assert([] {
    constexpr auto r = parse<bool>("False");
    return !r.value && r.remaining.empty();
}());

static_assert([] {
    constexpr auto r = parse<std::optional<bool>>("false");
    return !*r.value && r.remaining.empty();
}());

static_assert([] {
    constexpr auto r = parse<std::optional<bool>>("true");
    return *r.value && r.remaining.empty();
}());

static_assert([] {
    constexpr auto r = parse<std::optional<float>>("null");
    return !r.value.has_value() && r.remaining.empty();
}());

static_assert([] {
    auto r = parse<std::unique_ptr<bool>>("true");
    return *r.value && r.remaining.empty();
}());

static_assert([] {
    auto r = parse<std::unique_ptr<float>>("null");
    return r.value == nullptr && r.remaining.empty();
}());

static_assert([] {
    auto r = parse<std::optional<X>>("ABC");
    return *r.value == X::ABC && r.remaining.empty();
}());

static_assert([] {
    return "true" == to_string(true) && "false" == to_string(false) && "TRUE" == to_string<bool, true>(true) && "FALSE" == to_string<bool, true>(false);
}());

static_assert([] {
    const auto res1 = to_string(123) == "123";
    const auto res2 = to_string(-123) == "-123";
    const auto res3 = to_string(0) == "0";
    const auto res4 = to_string(-0) == "0";
    const auto res5 = to_string(1844674407370955161ULL) == "1844674407370955161";
    return res1 && res2 && res3 && res4 && res5;
}());
