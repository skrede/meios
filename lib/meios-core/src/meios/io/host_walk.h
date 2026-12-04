#ifndef HPP_GUARD_MEIOS_CORE_IO_HOST_WALK_H
#define HPP_GUARD_MEIOS_CORE_IO_HOST_WALK_H

#include <vector>
#include <optional>
#include <filesystem>

namespace meios::detail
{

// The platform reduces `x/..` before the filesystem is asked, so no link `x` names is walked for it.
inline constexpr bool parent_step_reduced_lexically = std::filesystem::path::preferred_separator == '\\';

struct climbed_link
{
    std::filesystem::path bound;
    std::filesystem::path spelling;
};

struct walked_landing
{
    std::vector<climbed_link> links;
    std::optional<std::filesystem::path> landing;
};

// The landing as the platform walks it, and each link a parent step climbs out of with the parent of that link's target;
// a host that reduces the step lexically, or a landing with no root, answers the lexical form alone.
walked_landing walk_landing(const std::filesystem::path &landing);

}

#endif
