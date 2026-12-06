#include "link_follow.h"
#include "beside_containment.h"

#include "meios/io/directory_source.h"

#include <vector>
#include <utility>
#include <algorithm>
#include <system_error>

namespace meios::detail
{

namespace
{

bool holds_parent_step(const std::filesystem::path &path)
{
    return std::ranges::any_of(path, [](const std::filesystem::path &element) { return element == ".."; });
}

std::filesystem::path compared_directory(const std::filesystem::path &stated)
{
    const std::filesystem::path kept = configured_root(stated);
    if(!holds_parent_step(kept))
        return kept;
    std::error_code error;
    const std::filesystem::path target = std::filesystem::canonical(kept, error);
    return error ? std::filesystem::path{} : target;
}

bool relatively_inside(const std::filesystem::path &relative)
{
    return !relative.empty() && relative != "." && *relative.begin() != std::filesystem::path("..");
}

std::filesystem::path canonical_or_empty(const std::filesystem::path &path)
{
    std::error_code error;
    std::filesystem::path canonical = std::filesystem::weakly_canonical(path, error);
    return error ? std::filesystem::path{} : canonical;
}

// Only the parents are canonicalized: the prefix's own name and what lies below it stay as spelled, so the
// link a follow judgment is about is never resolved here.
bool inside_through_alias(const std::filesystem::path &directory, const std::filesystem::path &path)
{
    std::optional<std::filesystem::path> parent;
    for(std::filesystem::path prefix = path.parent_path(); prefix.has_relative_path(); prefix = prefix.parent_path())
    {
        if(prefix.filename() != directory.filename())
            continue;
        if(!parent)
            parent = canonical_or_empty(directory.parent_path());
        if(!parent->empty() && canonical_or_empty(prefix.parent_path()) == *parent && relatively_inside(path.lexically_relative(prefix)))
            return true;
    }
    return false;
}

// Both sides are canonical, so an alias of a directory above the link never makes it lead back.
bool link_leads_back(const walked_link &link)
{
    std::error_code error;
    const std::filesystem::path spelled_in = std::filesystem::weakly_canonical(link.spelling.parent_path(), error);
    const std::filesystem::path relative   = spelled_in.lexically_relative(link.target);
    return error || (!relative.empty() && *relative.begin() != std::filesystem::path(".."));
}

}

bool spelled_inside(std::filesystem::path directory, const std::filesystem::path &path)
{
    directory = compared_directory(directory);
    if(!directory.has_filename())
        directory = directory.parent_path();
    if(directory.empty())
        return false;
    return relatively_inside(path.lexically_relative(directory)) || inside_through_alias(directory, path);
}

std::filesystem::path parent_resolved(const std::filesystem::path &link)
{
    std::error_code error;
    const std::filesystem::path parent = std::filesystem::weakly_canonical(link.parent_path(), error);
    return error ? link : parent / link.filename();
}

std::optional<std::filesystem::path> resolved_landing(const walked_landing &walked)
{
    if(!walked.landing)
        return std::nullopt;
    if(walked.links.empty())
        return std::filesystem::path{};
    std::error_code error;
    std::filesystem::path resolved = std::filesystem::weakly_canonical(*walked.landing, error);
    return error ? std::nullopt : std::optional{std::move(resolved)};
}

bool climb_bounded(const walked_link &link, const std::filesystem::path &resolved, link_policy links)
{
    return spelled_inside(links == link_policy::follow ? link.target : link.target.parent_path(), resolved);
}

bool leads_back(const walked_landing &walked)
{
    const std::optional<std::vector<walked_link>> along = links_along(*walked.landing);
    if(!along || !walked.descended)
        return true;
    return std::ranges::any_of(walked.links, link_leads_back) || std::ranges::any_of(*walked.descended, link_leads_back) || std::ranges::any_of(*along, link_leads_back);
}

std::optional<std::filesystem::path> followed_beside(const std::filesystem::path &directory, const std::filesystem::path &spec, link_policy links)
{
    std::optional<std::filesystem::path> link = links == link_policy::contained ? std::nullopt : beside_link(directory, spec);
    if(!link || links == link_policy::any)
        return link;
    std::error_code error;
    const std::filesystem::path canonical = std::filesystem::weakly_canonical(directory, error);
    const auto inside                     = [&](const std::filesystem::path &path) { return spelled_inside(directory, path) || (!error && spelled_inside(canonical, path)); };
    return walked_inside(*link, inside, links) ? link : std::nullopt;
}

}
