#include "host_walk.h"

#include <utility>
#include <algorithm>
#include <system_error>

namespace meios::detail
{

namespace
{

enum class prefix_read
{
    onward,
    absent,
    unreadable,
};

bool record_link(const std::filesystem::path &prefix, std::vector<walked_link> &links)
{
    std::error_code error;
    std::filesystem::path target = std::filesystem::canonical(prefix, error);
    if(error)
        return false;
    links.push_back({.target = std::move(target), .spelling = prefix});
    return true;
}

std::optional<std::filesystem::path> parent_step(const std::filesystem::path &prefix, std::vector<walked_link> &links)
{
    std::error_code error;
    const std::filesystem::file_status status = std::filesystem::symlink_status(prefix, error);
    if(status.type() == std::filesystem::file_type::not_found || (!error && !is_link(status)))
        return prefix.parent_path();
    if(error || !record_link(prefix, links))
        return std::nullopt;
    // POSIX takes a parent step after a link at the link's target, so the walk continues from that target's parent.
    return links.back().target.parent_path();
}

prefix_read read_prefix(const std::filesystem::path &prefix, std::vector<walked_link> &links)
{
    std::error_code error;
    const std::filesystem::file_status status = std::filesystem::symlink_status(prefix, error);
    if(status.type() == std::filesystem::file_type::not_found)
        return prefix_read::absent;
    if(error)
        return prefix_read::unreadable;
    if(is_link(status) && !record_link(prefix, links))
        return prefix_read::unreadable;
    return prefix_read::onward;
}

bool take(std::filesystem::path &prefix, const std::filesystem::path &element, std::vector<walked_link> &links, std::optional<std::vector<walked_link>> &descended)
{
    if(element.empty() || element == ".")
        return true;
    if(element != "..")
    {
        prefix /= element;
        if(descended && read_prefix(prefix, *descended) == prefix_read::unreadable)
            descended.reset();
        return true;
    }
    const std::optional<std::filesystem::path> parent = parent_step(prefix, links);
    if(parent)
        prefix = *parent;
    return parent.has_value();
}

}

bool is_link(std::filesystem::file_status status)
{
#if defined(_MSVC_STL_VERSION)
    if(status.type() == std::filesystem::file_type::junction)
        return true;
#endif
    return std::filesystem::is_symlink(status);
}

bool parent_step_reduced_lexically()
{
    return std::filesystem::path::preferred_separator == '\\';
}

bool element_trimmed_by_host()
{
    return std::filesystem::path::preferred_separator == '\\';
}

bool trimmed_element(const std::filesystem::path &element)
{
    const std::filesystem::path::string_type &spelled = element.native();
    if(spelled.empty() || element == "." || element == "..")
        return false;
    return spelled.back() == std::filesystem::path::value_type{'.'} || spelled.back() == std::filesystem::path::value_type{' '};
}

std::optional<operation_failure> refuse_trimmed(const std::filesystem::path &spelled, bool trims)
{
    const std::filesystem::path relative = spelled.relative_path();
    if(!trims || std::ranges::none_of(relative, [](const std::filesystem::path &element) { return trimmed_element(element); }))
        return std::nullopt;
    return operation_failure{operation_kind::status, std::make_error_code(std::errc::no_such_file_or_directory)};
}

std::filesystem::file_status status_as_kept(const std::filesystem::path &path, bool trims, std::error_code &error)
{
    if(!refuse_trimmed(path, trims))
        return std::filesystem::status(path, error);
    error = std::make_error_code(std::errc::no_such_file_or_directory);
    return std::filesystem::file_status(std::filesystem::file_type::not_found);
}

std::filesystem::file_status status_as_kept(const std::filesystem::path &path, std::error_code &error)
{
    return status_as_kept(path, element_trimmed_by_host(), error);
}

std::filesystem::path weakly_canonical_as_kept(const std::filesystem::path &path, bool trims, std::error_code &error)
{
    if(!refuse_trimmed(path, trims))
        return std::filesystem::weakly_canonical(path, error);
    std::filesystem::path kept = path.root_path();
    std::filesystem::path absent;
    for(const std::filesystem::path &element : path.relative_path())
        (absent.empty() && !trimmed_element(element) ? kept : absent) /= element;
    return (std::filesystem::weakly_canonical(kept, error) / absent).lexically_normal();
}

std::filesystem::path weakly_canonical_as_kept(const std::filesystem::path &path, std::error_code &error)
{
    return weakly_canonical_as_kept(path, element_trimmed_by_host(), error);
}

walked_landing walk_landing(const std::filesystem::path &landing)
{
    if(parent_step_reduced_lexically())
        return {.links = {}, .descended = std::vector<walked_link>{}, .landing = landing.lexically_normal()};
    if(!landing.has_root_path())
        return {.links = {}, .descended = std::nullopt, .landing = std::nullopt};
    std::vector<walked_link> links;
    std::optional<std::vector<walked_link>> descended = std::vector<walked_link>{};
    std::filesystem::path prefix                      = landing.root_path();
    for(const std::filesystem::path &element : landing.relative_path())
        if(!take(prefix, element, links, descended))
            return {.links = {}, .descended = std::nullopt, .landing = std::nullopt};
    return {.links = std::move(links), .descended = std::move(descended), .landing = std::move(prefix)};
}

std::optional<std::vector<walked_link>> links_along(const std::filesystem::path &walked)
{
    std::vector<walked_link> links;
    std::filesystem::path prefix = walked.root_path();
    for(const std::filesystem::path &element : walked.relative_path())
    {
        prefix /= element;
        const prefix_read read = read_prefix(prefix, links);
        if(read == prefix_read::absent)
            break;
        if(read == prefix_read::unreadable)
            return std::nullopt;
    }
    return links;
}

}
