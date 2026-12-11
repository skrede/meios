#ifndef HPP_GUARD_MEIOS_XACRO_FORMAT_SPEC_H
#define HPP_GUARD_MEIOS_XACRO_FORMAT_SPEC_H

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

namespace meios::detail
{

inline constexpr std::string_view oversized_count = "a format width or precision past 2147483647 does not size a field";

enum class spec_fault
{
    none,
    truncated,
    too_large,
};

struct format_flags
{
    bool left;
    bool plus;
    bool space;
    bool alternate;
    bool zero;
};

// A '*' width or precision is marked here and filled from the operands before the conversion runs.
struct format_spec
{
    format_flags flags;
    std::int32_t width;
    std::optional<std::int32_t> precision;
    std::optional<std::string_view> key;
    bool starred_width;
    bool starred_precision;
    char conversion;
    std::size_t end;
    spec_fault fault;
};

// The '%' sits just before `at`. A length modifier is skipped, as Python's printf-style formatting
// skips it, and the conversion letter is left for the caller to classify. A key views `format`.
format_spec read_format_spec(std::string_view format, std::size_t at);

}

#endif
