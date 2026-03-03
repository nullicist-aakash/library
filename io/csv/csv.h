#pragma once
#include <type_traits>
#include <meta>
#include <filesystem>
#include <string>
#include <generator>
#include <fstream>
#include <spdlog/spdlog.h>
#include "../../utils/parser.h"

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wrestrict"
#pragma GCC diagnostic ignored "-Wconversion"
#pragma GCC diagnostic ignored "-Wsign-conversion"
#pragma GCC diagnostic ignored "-Wshadow"
#pragma GCC diagnostic ignored "-Wstringop-truncation"

#include "fast-csv-cpp-parser.h"
#include "roman-csv/ostream.hpp"

#pragma GCC diagnostic pop

namespace io_utils::impl {
    template <typename T, bool assert_on_fail=false> requires std::is_aggregate_v<T>
    consteval bool is_csv_type() {
        constexpr auto ctx = std::meta::access_context::current();
        template for (constexpr auto member: std::define_static_array(std::meta::nonstatic_data_members_of(^^T, ctx))) {
            using mem_type = std::remove_cvref_t<decltype(std::declval<T>().[: member :])>;
            if constexpr (!utils::string_parsable<mem_type>) {
                if constexpr (assert_on_fail) {
                    constexpr auto member_type_name = std::meta::display_string_of(std::meta::type_of(member));
                    constexpr auto member_name = std::meta::display_string_of(member);
                    constexpr std::string_view message = std::define_static_string(std::string("Type not parsable: '") + member_type_name + " " + member_name + ";'");
                    static_assert(false, message);
                }
                return false;
            }
        }
        return true;
    }

    template <typename T>
    concept csv_type = is_csv_type<T, false>();

    template <csv_type T>
    consteval std::size_t get_num_members() {
        constexpr auto ctx = std::meta::access_context::current();
        return std::meta::nonstatic_data_members_of(^^T, ctx).size();
    }

    template <csv_type T>
    constexpr auto get_header() {
        constexpr auto ctx = std::meta::access_context::current();
        static constexpr auto num_members = std::meta::nonstatic_data_members_of(^^T, ctx).size();

        std::array<std::string, num_members> header;
        template for (std::size_t counter = 0; constexpr auto I: std::define_static_array(std::meta::nonstatic_data_members_of(^^T, ctx)))
            header[counter++] = std::meta::identifier_of(I);
        return header;
    }

    template <csv_type T>
    constexpr bool read(auto& reader, T& val) {
        using namespace std::string_literals;
        constexpr auto ctx = std::meta::access_context::current();
        static constexpr auto num_members = std::meta::nonstatic_data_members_of(^^T, ctx).size();

        std::array<std::string, num_members> members;
        auto& [...vals] = members;
        if (reader.read_row(vals...)) {
            template for (std::size_t counter = 0; constexpr auto member: std::define_static_array(std::meta::nonstatic_data_members_of(^^T, ctx))) {
                using mem_type = std::remove_cvref_t<decltype(std::declval<T>().[: member :])>;
                auto member_type_name = std::meta::display_string_of(std::meta::type_of(member));
                auto member_name = std::meta::display_string_of(member);
                utils::parse_result<mem_type> res = utils::parse<mem_type>(std::string_view(members[counter++]));
                if (!res.remaining.empty())
                    throw std::runtime_error("Unable to get the cell value '"s + member_type_name + " " + member_name + ";' from '" + members[counter - 1] + "'");
                val.[:member:] = res.value;
            }
        } else {
            return false;
        }

        return true;
    }
}

namespace io_utils {
    template <impl::csv_type T>
    std::generator<T> read_csv(std::filesystem::path filename) {
        SPDLOG_INFO("Reading the csv file for type {}: {}", std::meta::identifier_of(^^T), filename.c_str());
        using namespace std::string_literals;
        static constexpr auto num_members = impl::get_num_members<T>();
        impl::CSVReader<num_members, impl::trim_chars<' '>, impl::double_quote_escape<',', '\"'>> reader_(filename.c_str());

        const auto header = impl::get_header<T>();
        const auto& [...vals] = header;
        reader_.read_header(impl::ignore_extra_column, vals...);

        T value{};

        while (impl::read(reader_, value))
            co_yield value;
    }

    enum class csv_write_scheme {
        CREATE_NEW_FILE,
        APPEND_TO_EXISTING_FILE
    };

    template <impl::csv_type T>
    struct csv_writer {
        using difference_type = std::ptrdiff_t;

        constexpr explicit csv_writer(const std::filesystem::path& path, csv_write_scheme scheme) : csvs(std::make_unique<std::ofstream>(path, scheme == csv_write_scheme::CREATE_NEW_FILE ? std::ios::out | std::ios::trunc : std::ios::app)) {
            if (scheme == csv_write_scheme::APPEND_TO_EXISTING_FILE) {
                SPDLOG_INFO("Opening the CSV file in append mode for type {}: {}", std::meta::identifier_of(^^T), path.c_str());
                return;
            }
            SPDLOG_INFO("Opening the CSV file and writing from scratch for type {}: {}", std::meta::identifier_of(^^T), path.c_str());

            template for (const auto& col_name: impl::get_header<T>())
                csvs << col_name;
            csvs << ::text::csv::endl;
        }

        constexpr csv_writer(csv_writer&) = delete;
        constexpr csv_writer& operator=(const csv_writer& other) = delete;
        constexpr csv_writer(csv_writer&& other) noexcept : csvs(std::move(other.csvs)) {

        }
        constexpr csv_writer& operator=(csv_writer&& other) noexcept {
            this->csvs = std::move(other.csvs);
            return *this;
        }

        constexpr csv_writer& operator++(int) { return *this; }
        constexpr csv_writer& operator++() { return *this; }
        constexpr csv_writer& operator*() { return *this; }
        constexpr csv_writer& operator=(const T& value) {
            const auto& [...values] = value;
            template for (const auto& val: {values...})
                csvs << val;
            csvs << ::text::csv::endl;
            return *this;
        }

    private:
        ::text::csv::csv_ostream csvs;
    };
}
