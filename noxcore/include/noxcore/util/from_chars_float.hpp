// Decimal floating-point parsing, as std::from_chars does it (no leading blanks or '+'), also on
// standard libraries without its floating-point overloads (macOS before 26).
#pragma once

#include <charconv>
#include <fast_float.h>

namespace nox {

inline std::from_chars_result from_chars_float(const char* first, const char* last, float& value)
{
    const auto r = fast_float::from_chars(first, last, value, fast_float::chars_format::general);
    return {r.ptr, r.ec};
}

inline std::from_chars_result from_chars_float(const char* first, const char* last, double& value)
{
    const auto r = fast_float::from_chars(first, last, value, fast_float::chars_format::general);
    return {r.ptr, r.ec};
}

} // namespace nox
