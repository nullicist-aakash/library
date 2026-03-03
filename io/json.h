#pragma once
#define JSON_USE_IMPLICIT_CONVERSIONS 0
#include <nlohmann/json.hpp>
#include <concepts>
#include "../utils/enums.h"

namespace nlohmann {
    template <typename T> requires std::is_enum_v<T>
    struct adl_serializer<T> {
        static void to_json(json& j, const T& en) {
            j = std::string(utils::get_enum_name(en));
        }

        static void from_json(const json& j, T& en) {
            en = utils::get_enum<T>(j.get<std::string>());
        }
    };

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wconversion"
#pragma GCC diagnostic ignored "-Wshadow"
    template <typename T> requires std::is_class_v<T> && std::is_aggregate_v<T>
    struct adl_serializer<T> {
        static void to_json(json& j, const T& val) {
            constexpr auto ctx = std::meta::access_context::current();
            template for (constexpr auto member: std::define_static_array(std::meta::nonstatic_data_members_of(^^T, ctx)))
                j[std::meta::identifier_of(member)] = val.[:member:];
        }

        static void from_json(const json& j, T& val) {
            constexpr auto ctx = std::meta::access_context::current();
            template for (constexpr auto member: std::define_static_array(std::meta::nonstatic_data_members_of(^^T, ctx)))
                j.at(std::meta::identifier_of(member)).get_to(val.[:member:]);
        }
    };
#pragma GCC diagnostic pop
}
