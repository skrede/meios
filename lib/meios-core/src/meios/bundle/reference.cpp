#include "bundle_detail.h"

#include "meios/urdf/asset_uri.h"

#include <string>
#include <cstddef>
#include <optional>
#include <filesystem>
#include <string_view>

namespace meios::detail
{

namespace
{

std::optional<parsed_reference> parse_package(std::string_view original, bool is_texture)
{
    const std::string_view uri = after_scheme(original);
    const std::size_t slash = uri.find('/');
    if(slash == std::string_view::npos)
        return std::nullopt;
    return parsed_reference{ std::string(uri.substr(0, slash)), std::string(uri.substr(slash + 1)),
                             is_texture, false };
}

std::filesystem::path spelled_path(std::string_view original)
{
    const std::filesystem::path spelled =
        scheme_of(original) == "file" ? file_uri_to_path(original) : std::string(original);
    return spelled.lexically_normal();
}

// On Windows a path with a root but no drive is not absolute, yet names nothing below the document.
bool leaves_document(const std::filesystem::path &normal)
{
    return normal.has_root_path() || (!normal.empty() && *normal.begin() == "..");
}

}

std::optional<parsed_reference> parse_reference(std::string_view original, bool is_texture,
                                                std::string_view bundle_name)
{
    const asset_uri_form form = classify_asset_uri(original);
    if(form == asset_uri_form::package)
        return parse_package(original, is_texture);
    const std::filesystem::path path = spelled_path(original);
    const bool outside = form != asset_uri_form::relative || leaves_document(path);
    const std::filesystem::path kept = outside ? path.filename() : path;
    return parsed_reference{ std::string(bundle_name), kept.generic_string(), is_texture, outside };
}

std::string compose_child_reference(std::string_view ref, std::string_view pkg,
                                    std::string_view rel_dir)
{
    if(classify_asset_uri(ref) == asset_uri_form::package)
        return std::string(ref);
    std::string uri = "package://" + std::string(pkg) + '/';
    if(!rel_dir.empty())
        uri += std::string(rel_dir) + '/';
    return uri + std::string(ref);
}

}
