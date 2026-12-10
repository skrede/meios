#ifndef HPP_GUARD_MEIOS_XACRO_FORMAT_SPEC_H
#define HPP_GUARD_MEIOS_XACRO_FORMAT_SPEC_H

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

namespace meios::detail
{

enum class spec_fault
{
    none,
    truncated,
    keyed,
    starred,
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

struct format_spec
{
    format_flags flags;
    std::int32_t width;
    std::optional<std::int32_t> precision;
    char conversion;
    std::size_t end;
    spec_fault fault;
};

// The '%' sits just before `at`. A length modifier is skipped, as Python's printf-style formatting
// skips it, and the conversion letter is left for the caller to classify.
format_spec read_format_spec(std::string_view format, std::size_t at);

}

#endif
