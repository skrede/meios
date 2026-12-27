#include "bundle_detail.h"

#include "meios/bundle/manifest.h"

#include "meios/urdf/asset_uri.h"

#include "meios/io/source_stack.h"
#include "meios/io/resolved_asset.h"

#include "meios/diagnostic/level.h"
#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/diagnostic_code.h"
#include "meios/diagnostic/source_location.h"

#include <map>
#include <string>
#include <utility>
#include <optional>
#include <filesystem>
#include <string_view>

namespace meios::detail
{

std::string layout_dest(bool is_texture, std::string_view pkg_dir, std::string_view rel)
{
    const std::string_view root = is_texture ? "textures/" : "meshes/";
    return std::string(root) + std::string(pkg_dir) + '/' + std::string(rel);
}

std::string bundle_uri(std::string_view bundle_name, std::string_view dest)
{
    return "package://" + std::string(bundle_name) + '/' + std::string(dest);
}

std::filesystem::path source_root_of(const std::filesystem::path &resolved, std::string_view rel)
{
    std::filesystem::path root = resolved;
    const std::filesystem::path relative(rel);
    for(auto it = relative.begin(); it != relative.end(); ++it)
        root = root.parent_path();
    return root;
}

}

namespace meios
{

manifest_builder::manifest_builder(std::string bundle_name, collision_options opts,
                                   source_stack &sources, log_sink &log)
    : m_status(emit_status::ok), m_opts(opts), m_sources(sources),
      m_bundle_name(std::move(bundle_name)), m_manifest(), m_log(sources, log), m_uris(), m_roots(), m_texts(),
      m_children(), m_rewrites(), m_destinations()
{}

std::optional<std::filesystem::path> manifest_builder::locate_source(const reference_record &ref)
{
    if(ref.resolved_path)
        return std::filesystem::path(*ref.resolved_path);
    return std::nullopt;
}

std::optional<std::string> manifest_builder::pkg_dir(const std::string &pkg,
                                                     const std::filesystem::path &root)
{
    const std::string key = detail::normal_root(root);
    const std::map<std::string, std::string>::iterator it = m_roots.find(pkg);
    if(it == m_roots.end())
    {
        m_roots.emplace(pkg, key);
        return pkg;
    }
    if(it->second == key)
        return pkg;
    // The bundle's own name stands for the document's directory, and a link below it leads to files under another root.
    if(m_opts.hash_suffix_on_collision || pkg == m_bundle_name)
        return pkg + '-' + detail::collision_suffix(root);
    m_log.log(level::error, "package '" + pkg + "' claimed by two distinct source roots");
    m_status = emit_status::package_collision;
    return std::nullopt;
}

bool manifest_builder::claim(std::map<std::string, std::string> &holders, const std::string &name,
                             const std::string &file)
{
    const std::string holder = holders.try_emplace(name, file).first->second;
    if(holder == file)
        return true;
    m_log.log(level::error, "'" + name + "' would stand for two files, '" + holder + "' and '" + file + "'");
    m_status = emit_status::package_collision;
    return false;
}

// A layer may answer one file under a symbolic link and under its real path, so files are told apart by canonical path.
void manifest_builder::record(bool is_texture, const std::string &pkg, const std::string &rel,
                              const std::filesystem::path &source, const std::string &original)
{
    const std::string file = detail::normal_root(source);
    if(!claim(m_texts, original, file))
        return;
    if(const std::map<std::string, std::string>::const_iterator copied = m_uris.find(file); copied != m_uris.end())
    {
        m_rewrites[original] = copied->second;
        return;
    }
    const std::optional<std::string> dir = pkg_dir(pkg, detail::source_root_of(source, rel));
    if(!dir)
        return;
    const std::string dest = detail::layout_dest(is_texture, *dir, rel);
    if(!claim(m_destinations, std::filesystem::path(dest).lexically_normal().generic_string(), file))
        return;
    const std::string uri = detail::bundle_uri(m_bundle_name, dest);
    m_uris.emplace(file, uri);
    m_rewrites[original] = uri;
    const std::string rel_dir = std::filesystem::path(rel).parent_path().generic_string();
    m_manifest.entries.push_back(bundle_entry{ uri, source, dest, pkg, rel_dir });
}

void manifest_builder::add_reference(const reference_record &ref)
{
    const std::optional<detail::parsed_reference> parsed =
        detail::parse_reference(ref.original, ref.is_texture, m_bundle_name);
    if(!parsed)
    {
        m_log.log(level::error, source_location{ ref.original, 0, 0 },
                  "malformed " + std::string(detail::scheme_of(ref.original).value_or("")) + ":// reference '" + ref.original + "'");
        m_status = emit_status::malformed_reference;
        return;
    }
    const std::optional<std::filesystem::path> source = locate_source(ref);
    if(!source)
    {
        m_log.log(level::warn, diagnostic_code::unresolved_asset, source_location{},
                  "could not resolve reference '" + ref.original + "'");
        m_manifest.unresolved.push_back(ref.original);
        return;
    }
    const std::string pkg = parsed->outside ? m_bundle_name + '-' + detail::collision_suffix(*source) : parsed->pkg;
    record(parsed->is_texture, pkg, parsed->rel, *source, ref.original);
}

}
