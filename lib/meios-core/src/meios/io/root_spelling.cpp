#include "path_grammar.h"

#include "meios/io/resolved_asset.h"
#include "meios/io/directory_source.h"

#include <optional>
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
