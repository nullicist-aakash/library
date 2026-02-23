#pragma once
#include <type_traits>
#include <meta>
#include <format>

namespace utils {
    struct universal_formatter {
        constexpr auto parse(auto& ctx) { return ctx.begin(); }

        template <typename T> requires std::is_enum_v<T>
        auto format(T const& t, auto& ctx) const {
            template for (constexpr auto e : std::define_static_array(std::meta::enumerators_of(^^T)))
                if (t == [:e:]) {
                    auto out = std::format_to(ctx.out(), "{}", std::meta::identifier_of(e));
                    return out;
                }
            auto out = std::format_to(ctx.out(), "<unnamed>");
            return out;
        }

        template <typename T>
        auto format(T const& t, auto& ctx) const {
            std::string_view type_label = "(unnamed-type)";
            if constexpr (has_identifier(^^T))
                type_label = identifier_of(^^T);
            auto out = std::format_to(ctx.out(), "{}{{", type_label);

            auto delim = [first=true, &out]() mutable {
                if (!first) {
                    *out++ = ',';
                    *out++ = ' ';
                }
                first = false;
            };

            constexpr auto access_ctx = std::meta::access_context::unchecked();

            template for (constexpr auto base : define_static_array(bases_of(^^T, access_ctx))) {
                delim();
                out = std::format_to(out, "{}", static_cast<[: type_of(base) :] const&>(t));
            }

            template for (constexpr auto mem :
                          define_static_array(nonstatic_data_members_of(^^T, access_ctx))) {
                delim();

                std::string_view mem_label = "unnamed-member";
                if constexpr (has_identifier(mem)) mem_label = identifier_of(mem);

                if constexpr (is_bit_field(mem) && !has_identifier(mem))
                    out = std::format_to(out, "(unnamed-bitfield)");
                else
                    out = std::format_to(out, ".{}={}", mem_label, t.[:mem:]);
            }

            *out++ = '}';
            return out;
        }
    };
}