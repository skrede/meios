#ifndef HPP_GUARD_MEIOS_CORE_IO_HOST_WALK_H
#define HPP_GUARD_MEIOS_CORE_IO_HOST_WALK_H

#include <vector>
#include <optional>
#include <filesystem>

namespace meios::detail
{

// The platform reduces `x/..` before the filesystem is asked, so no link `x` names is walked for it. A function, not
// a constant, because MSVC refuses a constant condition under /W4 /WX (C4127).
bool parent_step_reduced_lexically();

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

// Each climbed link is bounded by its target's parent; a host that reduces the step lexically, or a landing with no
// root, answers the lexical form alone.
walked_landing walk_landing(const std::filesystem::path &landing);

}

#endif
