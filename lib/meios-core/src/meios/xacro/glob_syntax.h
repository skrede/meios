#ifndef HPP_GUARD_MEIOS_XACRO_GLOB_SYNTAX_H
#define HPP_GUARD_MEIOS_XACRO_GLOB_SYNTAX_H

#include "meios/detail/utf8.h"

#include <cstddef>
#include <optional>
#include <string_view>

namespace meios::detail
{

struct glob_class
{
    std::string_view members;
    std::size_t end;
    bool negated;
};

struct glob_span
{
    char32_t low;
    char32_t high;
};

utf8_point glob_point(std::string_view text, std::size_t at);

std::optional<glob_class> read_glob_class(std::string_view pattern, std::size_t open);

glob_span next_glob_span(std::string_view members, std::size_t &at);

}

#endif
