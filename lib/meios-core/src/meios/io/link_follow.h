#ifndef HPP_GUARD_MEIOS_CORE_IO_LINK_FOLLOW_H
#define HPP_GUARD_MEIOS_CORE_IO_LINK_FOLLOW_H

#include "host_walk.h"

#include "meios/xacro/link_policy.h"

#include <optional>
#include <algorithm>
#include <filesystem>

namespace meios::detail
{

// A directory holding `..` is judged by its target, a path spelled through an alias of the directory's location by
// that location's canonical form, and a path equal to the directory is not inside it.
bool spelled_inside(std::filesystem::path directory, const std::filesystem::path &path);

// The link's own name kept and its parent canonicalized, so an alias above the link never hides where it is spelled.
std::filesystem::path parent_resolved(const std::filesystem::path &link);

// The walked landing's canonical form, empty when no link was climbed; nothing when it cannot be computed.
std::optional<std::filesystem::path> resolved_landing(const walked_landing &walked);

// Under `follow` a climbed link bounds the landing at its target, under `any` at its target's parent.
bool climb_bounded(const walked_link &link, const std::filesystem::path &resolved, link_policy links);

// A walk leads back when a link it passed, climbed or descended, or a link on its landing has as its target the
// directory it is spelled in or an ancestor of it; a walk passing a link that cannot be read leads back.
bool leads_back(const walked_landing &walked);

template<typename Inside>
bool walked_inside(const std::filesystem::path &landing, const Inside &inside, link_policy links)
{
    if(links == link_policy::contained)
        return false;
    const walked_landing walked                         = walk_landing(landing);
    const std::optional<std::filesystem::path> resolved = resolved_landing(walked);
    const auto spelled                                  = [&inside](const walked_link &link) { return inside(link.spelling) || inside(parent_resolved(link.spelling)); };
    const auto bounded                                  = [&resolved, links](const walked_link &link) { return resolved && climb_bounded(link, *resolved, links); };
    if(!walked.landing)
        return false;
    if(links == link_policy::any)
        return inside(*walked.landing) || std::ranges::any_of(walked.links, [&](const walked_link &link) { return spelled(link) && bounded(link); });
    return resolved && std::ranges::all_of(walked.links, bounded) && !leads_back(walked) && (inside(*walked.landing) || std::ranges::any_of(walked.links, spelled));
}

// A spelling read beside a directory, followed per level; `follow` judges the walk against that directory alone.
std::optional<std::filesystem::path> followed_beside(const std::filesystem::path &directory, const std::filesystem::path &spec, link_policy links);

}

#endif
