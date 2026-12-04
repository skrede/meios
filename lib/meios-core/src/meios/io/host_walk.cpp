#include "host_walk.h"

#include <utility>
#include <system_error>

namespace meios::detail
{

namespace
{

std::optional<std::filesystem::path> parent_step(const std::filesystem::path &prefix, std::vector<climbed_link> &links)
{
    std::error_code error;
    const std::filesystem::file_status status = std::filesystem::symlink_status(prefix, error);
    if(status.type() == std::filesystem::file_type::not_found || (!error && !std::filesystem::is_symlink(status)))
        return prefix.parent_path();
    if(error)
        return std::nullopt;
    // POSIX takes a parent step after a link at the link's target, so the walk continues from that target's parent.
    const std::filesystem::path target = std::filesystem::canonical(prefix, error);
    if(error)
        return std::nullopt;
    links.push_back({.bound = target.parent_path(), .spelling = prefix});
    return target.parent_path();
}

bool take(std::filesystem::path &prefix, const std::filesystem::path &element, std::vector<climbed_link> &links)
{
    if(element.empty() || element == ".")
        return true;
    if(element != "..")
    {
        prefix /= element;
        return true;
    }
    const std::optional<std::filesystem::path> parent = parent_step(prefix, links);
    if(parent)
        prefix = *parent;
    return parent.has_value();
}

}

bool parent_step_reduced_lexically()
{
    return std::filesystem::path::preferred_separator == '\\';
}

walked_landing walk_landing(const std::filesystem::path &landing)
{
    if(parent_step_reduced_lexically() || !landing.has_root_path())
        return {.links = {}, .landing = landing.lexically_normal()};
    std::vector<climbed_link> links;
    std::filesystem::path prefix = landing.root_path();
    for(const std::filesystem::path &element : landing.relative_path())
        if(!take(prefix, element, links))
            return {.links = {}, .landing = std::nullopt};
    return {.links = std::move(links), .landing = std::move(prefix)};
}

}
