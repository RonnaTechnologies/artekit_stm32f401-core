#pragma once

#pragma push_macro("min")
#pragma push_macro("max")
#undef min
#undef max

#include <array>
#include <charconv>
#include <string>
#include <string_view>

consteval void print_size(std::string_view name, std::size_t n)
{
    std::array<char, 20U> buf{};
    auto res = std::to_chars(buf.data(), buf.data() + buf.size(), n);
    std::string msg{ name };
    msg += " = ";
    msg.append(buf.data(), res.ptr);
    __builtin_constexpr_diag(0, "", msg);
}


#pragma pop_macro("max")
#pragma pop_macro("min")