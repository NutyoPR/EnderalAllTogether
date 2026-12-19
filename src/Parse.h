#pragma once

#include <charconv>
#include <cmath>
#include <string_view>
#include <type_traits>

namespace EAT
{
    // A number that is the whole text, nothing before or after it (a float also has to be finite). For everything read
    // from the party's messages and the ini.
    template <class T>
    bool ParseNumber(std::string_view a_text, T& a_out, int a_base = 10)
    {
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
}
