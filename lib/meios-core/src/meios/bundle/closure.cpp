#include "bundle_detail.h"

#include "meios/bundle/manifest.h"
#include "meios/bundle/scanner_registry.h"

#include "meios/xacro/include_target.h"

#include "meios/io/source_stack.h"
#include "meios/io/source_lookup.h"
#include "meios/io/resolved_asset.h"

#include "meios/diagnostic/level.h"
#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/diagnostic_code.h"
#include "meios/diagnostic/source_location.h"
#include "meios/diagnostic/operation_failure.h"

#include <string>
#include <vector>
#include <cctype>
#include <cstddef>
#include <utility>
#include <optional>
#include <filesystem>
#include <string_view>
#include <system_error>

namespace meios::detail
{

namespace
{

std::optional<std::string> refuse_child(log_sink &log, const std::string &child, const source_location &where,
                                        const operation_failure &cause)
{
    if(cause.operation == operation_kind::contain)
        log.log(level::error, diagnostic_code::uncontained_asset, where, "refused reference \"" + child + "\" that leads out of every directory its source admits");
    else
        log.log(level::error, diagnostic_code::cannot_open, where, cause,
                "cannot " + std::string(to_string(cause.operation)) + " reference \"" + child + "\": " + cause.native.message());
    return std::nullopt;
}

}

std::string extension_of(const std::filesystem::path &source)
{
    std::string ext = source.extension().string();
    if(!ext.empty() && ext.front() == '.')
        ext.erase(ext.begin());
    return ext;
}

bool is_texture_extension(std::string ext)
{
    for(char &c : ext)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    static const std::string_view kinds[] = { "png", "jpg", "jpeg", "tga",
                                              "bmp", "gif", "dds", "tif", "tiff" };
    for(std::string_view kind : kinds)
        if(ext == kind)
            return true;
    return false;
}

}

namespace meios
{

// An undeterminable status is a refusal with its native cause, never a missing file, as in the asset layer.
std::optional<std::string> manifest_builder::resolve_child(const std::string &child, const std::filesystem::path &parent)
{
    const std::optional<detail::parsed_reference> parsed = detail::parse_reference(child, false, m_bundle_name);
    if(!parsed)
        return std::nullopt;
    const source_location where{ parent, 0, 0 };
    const source_lookup_result hit = m_sources.try_locate(parsed->pkg, parsed->rel, where, m_log);
    if(!hit)
        return detail::refuse_child(m_log, child, where, hit.error());
    if(!*hit)
        return std::nullopt;
    std::error_code failed;
    const std::filesystem::file_status state = std::filesystem::status((*hit)->path(), failed);
    if(failed)
        return detail::refuse_child(m_log, child, where, operation_failure{ operation_kind::status, failed });
    if(!std::filesystem::is_regular_file(state))
        return std::nullopt;
    return (*hit)->path().string();
}

// A mesh reached through a link has two places. The file beside the one it is named at counts only where the one it
// really lies at holds none.
bool manifest_builder::lies_beside(const std::string &file, const std::string &ref, const bundle_entry &mesh)
{
    std::error_code error;
    const std::filesystem::path found  = detail::located_key(file);
    const std::filesystem::path beside = mesh.copy_source.parent_path() / ref;
    if(detail::located_key(beside) == found || std::filesystem::exists(beside, error))
        return detail::located_key(beside) == found;
    log_sink silent;
    const std::filesystem::path name = std::filesystem::path(mesh.ref_dir) / std::filesystem::path(mesh.dest_relative).filename();
    const source_lookup_result held  = m_sources.try_locate(mesh.ref_package, name.generic_string(), silent);
    if(!held || !*held || !(*held)->named() || detail::located_key((*held)->path()) != detail::located_key(mesh.copy_source))
        return false;
    return detail::located_key((*held)->named()->parent_path() / ref) == found;
}

void manifest_builder::scan_entry(scanner_registry &registry, bundle_entry entry)
{
    resolved_asset asset{ entry.copy_source };
    const std::vector<std::string> refs =
        registry.scan(detail::extension_of(entry.copy_source), asset, m_log);
    for(const std::string &ref : refs)
    {
        const std::string child =
            detail::compose_child_reference(ref, entry.ref_package, entry.ref_dir);
        // The bundle's own name stands for the document's directory, so a package of that name may hold another file.
        const bool borrowed = child != ref && entry.ref_package == m_bundle_name;
        // De-duplication downstream is keyed on the resolved source, so this set of composed spellings is what spares a
        // second parent naming one child a second lookup and a second record.
        if(!m_children.insert(borrowed ? child + '\n' + entry.copy_source.parent_path().string() : child).second)
            continue;
        const bool is_texture = detail::is_texture_extension(detail::extension_of(child));
        std::optional<std::string> file = resolve_child(child, entry.copy_source);
        if(file && borrowed && !lies_beside(*file, ref, entry))
            file.reset();
        add_reference(reference_record{ child, std::move(file), is_texture });
    }
}

void manifest_builder::close_over(scanner_registry &registry)
{
    for(std::size_t index = 0; index < m_manifest.entries.size(); ++index)
        scan_entry(registry, m_manifest.entries[index]);
}

}
