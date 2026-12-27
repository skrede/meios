#ifndef HPP_GUARD_MEIOS_XACRO_GLOB_MATCH_H
#define HPP_GUARD_MEIOS_XACRO_GLOB_MATCH_H

#include <cstdint>
#include <string_view>

namespace meios::detail
{

enum class glob_case : uint8_t
{
    exact,
    folded,
};

// Windows file names compare without case, so matching them does too; Python folds full Unicode, this folds ASCII only.
glob_case host_glob_case();

bool has_glob_magic(std::string_view text);

bool glob_match(std::string_view pattern, std::string_view name, glob_case rule);

}

#endif
