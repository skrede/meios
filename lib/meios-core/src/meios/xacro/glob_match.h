#ifndef HPP_GUARD_MEIOS_XACRO_GLOB_MATCH_H
#define HPP_GUARD_MEIOS_XACRO_GLOB_MATCH_H

#include <string_view>

namespace meios::detail
{

bool has_glob_magic(std::string_view text);

bool glob_match(std::string_view pattern, std::string_view name);

}

#endif
