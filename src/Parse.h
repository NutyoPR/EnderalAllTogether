#pragma once

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cmath>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace EAT
{
    // A number that is the whole text, nothing before or after it (a float also has to be finite). For everything read
    // from the party's messages and the ini.
    template <class T>
    bool ParseNumber(std::string_view a_text, T& a_out, int a_base = 10)
    {
        if (a_text.empty())
            return false;
        const auto first = a_text.data();
        const auto last = first + a_text.size();
        if constexpr (std::is_floating_point_v<T>) {
            const auto [end, error] = std::from_chars(first, last, a_out);
            return error == std::errc{} && end == last && std::isfinite(a_out);
        } else {
            const auto [end, error] = std::from_chars(first, last, a_out, a_base);
            return error == std::errc{} && end == last;
        }
    }

    // The pieces of a_text between a_separator, empty ones included ("a;b;" gives "a", "b", ""). Views into a_text.
    inline std::vector<std::string_view> Split(std::string_view a_text, char a_separator)
    {
        std::vector<std::string_view> parts;
        for (;;) {
            const auto at = a_text.find(a_separator);
            parts.push_back(a_text.substr(0, at));
            if (at == std::string_view::npos)
                return parts;
            a_text.remove_prefix(at + 1);
        }
    }

    // ASCII lower case: editor IDs, paths and message names compare without case.
    inline std::string Lower(std::string_view a_text)
    {
        std::string out(a_text);
        std::ranges::transform(out, out.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return out;
    }
}
