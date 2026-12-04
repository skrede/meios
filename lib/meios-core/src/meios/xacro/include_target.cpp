#include "include_target.h"

#include "meios/io/host_walk.h"

#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <algorithm>
#include <filesystem>
#include <string_view>
#include <system_error>

namespace meios::detail
{

namespace
{

struct element
{
    std::string_view text;
    std::size_t end;
};

std::vector<element> elements(std::string_view text, const path_grammar &grammar)
{
    std::vector<element> out;
    for(std::size_t i = 0; i <= text.size();)
    {
        const std::size_t slash = std::min(text.find_first_of(grammar.separators, i), text.size());
        const std::string_view seg = text.substr(i, slash - i);
        if(!seg.empty() && seg != ".")
            out.push_back(element{ seg, slash });
        i = slash + 1;
    }
    return out;
}

std::string joined(const std::vector<std::string_view> &parts)
{
    std::string out;
    for(std::string_view part : parts)
        out += (out.empty() ? "" : "/") + std::string(part);
    return out;
}

struct root_kind
{
    bool drive;
    bool separator;

    bool operator==(const root_kind &) const = default;
};

root_kind root_kind_of(std::string_view text, const path_grammar &grammar)
{
    const std::size_t root  = root_length(text, grammar);
    const std::size_t drive = root >= 2 && text[1] == ':' ? 2 : 0;
    return root_kind{ .drive = drive != 0, .separator = root > drive };
}

std::string lookups_text(const include_lookups &asked)
{
    if(!asked.served_package)
        return "beside the document that writes it";
    const std::string package = "in the package \"" + *asked.served_package + '"';
    if(!asked.beside)
        return package + " that served the document that writes it";
    return "beside the document that writes it, then " + package + " that served that document";
}

std::optional<std::size_t> last_parent_step(const std::vector<element> &parts)
{
    for(std::size_t i = parts.size(); i-- > 0;)
        if(parts[i].text == "..")
            return i;
    return std::nullopt;
}

bool climbs_out_of(const std::vector<element> &parts, std::size_t at)
{
    std::int32_t depth = 0;
    for(std::size_t i = at + 1; i < parts.size(); ++i)
        if((depth += parts[i].text == ".." ? -1 : 1) < 0)
            return true;
    return false;
}

std::optional<std::size_t> link_among(const std::filesystem::path &directory, const std::vector<element> &parts, std::size_t step)
{
    std::filesystem::path walked = directory;
    for(std::size_t i = 0; i < step; ++i)
    {
        std::error_code error;
        const std::filesystem::file_status status = std::filesystem::symlink_status(walked /= std::string(parts[i].text), error);
        if(error)
            return std::nullopt;
        if(std::filesystem::is_symlink(status) && parts[i].text != ".." && climbs_out_of(parts, i))
            return i;
    }
    return std::nullopt;
}

std::string package_unresolved(const std::string &package, const std::string &normalized, const std::string &written, const std::optional<std::string> &link)
{
    const std::vector<element> parts      = elements(written, native_paths);
    const std::optional<std::size_t> step = last_parent_step(parts);
    if(!step)
        return package + '/' + normalized + '"';
    const std::string uri = "package://" + package + '/' + written + '"';
    if(!link)
        return uri;
    const std::string rest = written.substr(std::min(parts[*step].end + 1, written.size()));
    return uri + ": the parent step after the link \"" + package + '/' + *link + "\" was taken at the link's target, and \"" + rest + "\" is missing where it led";
}

}

include_target split_target(std::string_view raw)
{
    if(raw.rfind("package://", 0) == 0)
    {
        std::string_view rest = raw.substr(10);
        std::size_t slash = rest.find('/');
        if(slash == std::string_view::npos)
            return { std::string(rest), {} };
        return { std::string(rest.substr(0, slash)), std::string(rest.substr(slash + 1)) };
    }
    return { {}, std::string(raw) };
}

bool is_separator(char c)
{
    return native_paths.separators.find(c) != std::string_view::npos;
}

std::optional<std::size_t> directory_prefix(std::string_view text, std::string_view directory, const path_grammar &grammar)
{
    const std::vector<element> held    = elements(directory, grammar);
    const std::vector<element> written = elements(text, grammar);
    if(held.empty() || written.size() < held.size() || root_kind_of(text, grammar) != root_kind_of(directory, grammar))
        return std::nullopt;
    for(std::size_t i = 0; i < held.size(); ++i)
        if(written[i].text != held[i].text)
            return std::nullopt;
    return written[held.size() - 1].end;
}

std::string normalize_relative(std::string_view rel, bool &escaped, const path_grammar &grammar)
{
    std::vector<std::string_view> parts;
    escaped = false;
    for(const element &each : elements(rel.substr(root_length(rel, grammar)), grammar))
    {
        if(each.text != "..")
            parts.push_back(each.text);
        else if(parts.empty())
            return (escaped = true, std::string{});
        else
            parts.pop_back();
    }
    const std::string kept = joined(parts);
    return rooted(kept, grammar) ? normalize_relative(kept, escaped, grammar) : kept;
}

std::filesystem::path located_key(const std::filesystem::path &located)
{
    std::error_code canon_ec;
    std::filesystem::path canonical = std::filesystem::weakly_canonical(located, canon_ec);
    return canon_ec ? located : canonical;
}

std::optional<std::string> link_before_parent(const std::filesystem::path &directory, const std::string &relative, const path_grammar &grammar)
{
    const std::vector<element> parts      = elements(relative, grammar);
    const std::optional<std::size_t> step = last_parent_step(parts);
    if(parent_step_reduced_lexically() || !step || *step + 1 == parts.size())
        return std::nullopt;
    const std::optional<std::size_t> link = link_among(directory, parts, *step);
    return link ? std::optional<std::string>(relative.substr(0, parts[*link].end)) : std::nullopt;
}

// A spelling with no package is named as the document wrote it, because its normalized form
// joined onto an empty package reads as an absolute path nobody wrote; one holding a parent step is
// named as written, because the walk that missed took that step where the operating system resolved it.
std::string unresolved_message(const std::string &package, const std::string &normalized, const std::string &written, const include_lookups &asked,
                               const std::optional<std::string> &link)
{
    if(!package.empty())
        return "xacro:include could not resolve \"" + package_unresolved(package, normalized, written, link);
    return "xacro:include could not resolve \"" + written + "\": looked for it " + lookups_text(asked);
}

}
