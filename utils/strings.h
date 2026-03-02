#pragma once
#include <string>
#include <vector>
#include <algorithm>
#include <type_traits>
#include <cstddef>
#include <meta>

namespace utils {
    template <std::size_t N>
    struct fixed_string {
        char data[N];

        constexpr fixed_string(const char (&str)[N]) : data{} {
            for (std::size_t i = 0; i < N; ++i)
                data[i] = str[i];
        }

        constexpr operator std::string_view() const {
            return {data, N - 1};
        }
    };

    template <typename T>
    concept is_fixed_string = std::meta::template_of(^^T) == ^^fixed_string;

    constexpr inline void replace_all(std::string& str, const std::string& from, const std::string& to) {
        if (from.empty()) return;

        size_t start_pos = 0;
        while ((start_pos = str.find(from, start_pos)) != std::string::npos)
        {
            str.replace(start_pos, from.length(), to);
            start_pos += to.length();  // Move past the replacement
        }
    }

    constexpr inline std::vector<std::string> split(const std::string& str, const std::string& delimiter)
    {
        std::vector<std::string> tokens;
        if (delimiter.empty()) return tokens;

        size_t start = 0;
        size_t end;

        while ((end = str.find(delimiter, start)) != std::string::npos)
        {
            tokens.emplace_back(str.substr(start, end - start));
            start = end + delimiter.length();
        }

        tokens.emplace_back(str.substr(start));
        return tokens;
    }

    constexpr inline std::string join(const std::vector<std::string>& parts,
                 const std::string& delimiter)
    {
        if (parts.empty()) return "";

        std::string result;

        // Precompute size to avoid reallocations
        size_t total_size = 0;
        for (const auto& p : parts)
            total_size += p.size();
        total_size += delimiter.size() * (parts.size() - 1);

        result.reserve(total_size);

        result += parts[0];
        for (size_t i = 1; i < parts.size(); ++i)
        {
            result += delimiter;
            result += parts[i];
        }

        return result;
    }

    constexpr inline std::vector<std::string_view> split_views(std::string_view s, std::string_view delim)
    {
        std::vector<std::string_view> result;

        std::size_t pos = 0;
        while (true) {
            const auto next = s.find(delim, pos);
            if (next == std::string::npos) {
                result.emplace_back(s.data() + pos, s.size() - pos);
                break;
            }
            result.emplace_back(s.data() + pos, next - pos);
            pos = next + delim.size();
        }
        return result;
    }

    constexpr bool isspace(unsigned char c) {
        return c == '\t' || c == '\n' || c == '\v' || c == '\f' || c == '\r' || c == ' ';
    }

    constexpr void ltrim(std::string &s) {
        s.erase(s.begin(), std::find_if(s.begin(), s.end(), [](unsigned char ch) {
            return !isspace(ch);
        }));
    }

    constexpr void rtrim(std::string &s) {
        s.erase(std::find_if(s.rbegin(), s.rend(), [](unsigned char ch) {
            return !isspace(ch);
        }).base(), s.end());
    }

    constexpr void trim(std::string &s) {
        ltrim(s);
        rtrim(s);
    }
}
