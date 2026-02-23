#pragma once
#include <type_traits>
#include <meta>
#include <filesystem>
#include <string>
#include "../../utils/parser.h"

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wrestrict"
#pragma GCC diagnostic ignored "-Wconversion"
#pragma GCC diagnostic ignored "-Wsign-conversion"
#pragma GCC diagnostic ignored "-Wshadow"
#pragma GCC diagnostic ignored "-Wstringop-truncation"

#include "fast-csv-cpp-parser.h"

#pragma GCC diagnostic pop

namespace io_utils::impl {
    template <typename T> requires std::is_aggregate_v<T>
    consteval bool is_csv_type() {
        constexpr auto ctx = std::meta::access_context::current();
        template for (constexpr auto member: std::define_static_array(std::meta::nonstatic_data_members_of(^^T, ctx))) {
            using mem_type = std::remove_cvref_t<decltype(std::declval<T>().[: member :])>;
            if constexpr (!utils::string_parsable<mem_type>) {
                constexpr auto member_type_name = std::meta::display_string_of(std::meta::type_of(member));
                constexpr auto member_name = std::meta::display_string_of(member);
                constexpr std::string_view message = std::define_static_string(std::string("Type not parsable: '") + member_type_name + " " + member_name + ";'");
                static_assert(false, message);
                return false;
            }
        }
        return true;
    }

    template <typename T>
    concept csv_type = is_csv_type<T>();

    template <csv_type T>
    consteval std::size_t get_num_members() {
        constexpr auto ctx = std::meta::access_context::current();
        return std::meta::nonstatic_data_members_of(^^T, ctx).size();
    }
}

namespace io_utils {
    template <impl::csv_type T>
    class csv_reader {
        static constexpr auto num_members = impl::get_num_members<T>();

        struct sentinel {};

        class iterator {
        public:
            using iterator_category = std::input_iterator_tag;
            using value_type        = T;
            using difference_type   = std::ptrdiff_t;
            using pointer           = const T*;
            using reference         = const T&;

            iterator() = default;

            explicit iterator(const std::filesystem::path& filename) : reader_(filename.c_str())
            {
                constexpr auto ctx = std::meta::access_context::current();
                std::array<std::string, num_members> members;
                template for (std::size_t counter = 0; constexpr auto I: std::define_static_array(std::meta::nonstatic_data_members_of(^^T, ctx)))
                    members[counter++] = std::meta::identifier_of(I);
                const auto& [...header] = members;
                reader_.read_header(impl::ignore_extra_column, header...);
                ++(*this);
            }

            reference operator*() const { return buffer_; }
            pointer operator->() const { return &(buffer_); }

            iterator& operator++() {
                using namespace std::string_literals;
                constexpr auto ctx = std::meta::access_context::current();
                std::array<std::string, num_members> tmp;
                if (auto& [...vals] = tmp; !at_end_ && reader_.read_row(vals...)) {
                    template for (std::size_t counter = 0; constexpr auto member: std::define_static_array(std::meta::nonstatic_data_members_of(^^T, ctx))) {
                        using mem_type = std::remove_cvref_t<decltype(std::declval<T>().[: member :])>;
                        auto member_type_name = std::meta::display_string_of(std::meta::type_of(member));
                        auto member_name = std::meta::display_string_of(member);
                        utils::parse_result<mem_type> res = utils::parse<mem_type>(std::string_view(tmp[counter++]));
                        if (!res.remaining.empty())
                            throw std::runtime_error("Unable to get the cell value '"s + member_type_name + " " + member_name + ";' from '" + tmp[counter - 1] + "'");
                        buffer_.[:member:] = res.value;
                    }
                } else {
                    at_end_ = true;
                }
                return *this;
            }

            iterator operator++(int) {
                iterator tmp = *this;
                ++(*this);
                return tmp;
            }

            bool operator==(const sentinel&) const {
                return at_end_;
            }

            bool operator!=(const sentinel&) const {
                return !at_end_;
            }

        private:
            impl::CSVReader<num_members, impl::trim_chars<' '>, impl::double_quote_escape<',', '\"'>> reader_;
            T buffer_;
            bool at_end_ = false;
        };

    public:
        explicit csv_reader(const std::filesystem::path& _filename) : filename(_filename)
        {

        }

        iterator begin() { return iterator(filename); }
        constexpr static auto end()   { return sentinel{}; }

    private:
        std::filesystem::path filename;
    };
}
