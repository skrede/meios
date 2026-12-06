#include "path_grammar.h"

#include "meios/io/resolved_asset.h"
#include "meios/io/directory_source.h"

#include <vector>
#include <cstddef>
#include <optional>
#include <algorithm>
#include <filesystem>
#include <string_view>
#include <system_error>

namespace meios
{

std::filesystem::path detail::absolute_base(const std::filesystem::path &root)
{
    if(root.empty())
        return root;
    std::error_code ec;
    const std::filesystem::path full = std::filesystem::absolute(root, ec);
    return ec ? root : full;
}

std::filesystem::path detail::configured_root(const std::filesystem::path &root)
{
    const std::filesystem::path full = absolute_base(root);
    std::filesystem::path kept       = full.root_path();
    for(const std::filesystem::path &element : full.relative_path())
        if(element != ".")
            kept /= element;
    return kept;
}

namespace
{

std::vector<std::filesystem::path> spelled_elements(const std::filesystem::path &path)
{
    std::vector<std::filesystem::path> kept;
    for(const std::filesystem::path &element : path)
        if(!element.empty() && element != ".")
            kept.push_back(element);
    return kept;
}

bool leads_with_dot(const std::filesystem::path &relative, const std::vector<std::filesystem::path> &written)
{
    return !written.empty() && relative.begin() != relative.end() && *relative.begin() == ".";
}

// The two manifests ROS package discovery accepts, in the order it looks for them.
std::filesystem::file_type manifest_type(const std::filesystem::path &directory, std::error_code &error)
{
    std::filesystem::file_type type = std::filesystem::file_type::not_found;
    for(const std::string_view name : {std::string_view{"package.xml"}, std::string_view{"manifest.xml"}})
    {
        type = std::filesystem::status(directory / name, error).type();
        if(type == std::filesystem::file_type::regular || (error && type != std::filesystem::file_type::not_found))
            break;
    }
    return type;
}

// A find under a root of dots alone writes a package directory that holds its `package.xml` or `manifest.xml`.
bool names_manifest_directory(const std::filesystem::path &root, const std::vector<std::filesystem::path> &written)
{
    std::filesystem::path directory = detail::absolute_base(root);
    for(std::size_t at = 0; at + 1 < written.size() && written[at] != ".."; ++at)
    {
        directory /= written[at];
        std::error_code error;
        const std::filesystem::file_type manifest = manifest_type(directory, error);
        if(manifest == std::filesystem::file_type::regular)
            return true;
        if(error && manifest != std::filesystem::file_type::not_found)
            return false;
    }
    return false;
}

std::optional<std::size_t> leading_elements(const std::filesystem::path &root, const std::filesystem::path &relative, const std::vector<std::filesystem::path> &written)
{
    if(root.empty() || root.is_absolute())
        return std::nullopt;
    const std::vector<std::filesystem::path> leading = spelled_elements(root);
    if(leading.empty())
        return leads_with_dot(relative, written) && names_manifest_directory(root, written) ? std::optional<std::size_t>{0} : std::nullopt;
    if(leading.size() >= written.size() || !std::equal(leading.begin(), leading.end(), written.begin()))
        return std::nullopt;
    return leading.size();
}

}

std::optional<std::filesystem::path> detail::led_by_relative_root(const std::filesystem::path &relative, const std::vector<std::filesystem::path> &roots)
{
    const std::vector<std::filesystem::path> written = spelled_elements(relative);
    for(const std::filesystem::path &root : roots)
    {
        const std::optional<std::size_t> leading = leading_elements(root, relative, written);
        if(!leading)
            continue;
        std::filesystem::path joined = absolute_base(root);
        for(auto element = written.begin() + static_cast<std::ptrdiff_t>(*leading); element != written.end(); ++element)
            joined /= *element;
        return joined;
    }
    return std::nullopt;
}

resolved_asset detail::spelled_hit(const resolved_asset &hit, const std::optional<std::filesystem::path> &spelling)
{
    if(!spelling || !hit.named() || !hit.source_root() || !hit.source_relative())
        return hit;
    return resolved_asset{hit.path(), *hit.source_root(), *hit.source_relative(), *hit.named(), *spelling};
}

resolved_asset detail::spelled_hit(const resolved_asset &hit, const std::filesystem::path &written_root, std::string_view package, std::string_view relative)
{
    return spelled_hit(hit, join_under(written_root, package, relative));
}

}
