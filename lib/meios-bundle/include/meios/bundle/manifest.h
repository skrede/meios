#ifndef HPP_GUARD_MEIOS_BUNDLE_MANIFEST_H
#define HPP_GUARD_MEIOS_BUNDLE_MANIFEST_H

#include "meios/bundle/result.h"
#include "meios/bundle/urdf_writer.h"
#include "meios/bundle/scanner_registry.h"

#include "meios/io/source_stack.h"
#include "meios/io/unpacked_display.h"

#include "meios/diagnostic/log_sink.h"

#include <map>
#include <string>
#include <vector>
#include <optional>
#include <filesystem>
#include <unordered_set>

namespace meios
{

struct bundle_entry
{
    std::string rewritten_uri;
    std::filesystem::path copy_source;
    std::string dest_relative;
    std::string ref_package;
    std::string ref_dir;
};

struct asset_manifest
{
    std::vector<bundle_entry> entries;
    std::vector<std::string> unresolved;
};

// The default is a loud fail; only the opt-in renames a same-name, other-root package to <pkg>-<hash8> to keep both.
struct collision_options
{
    bool hash_suffix_on_collision;
};

// A reference arriving with no resolved path is never resolved here: the resolver already decided it. No disk writes.
class manifest_builder
{
public:
    manifest_builder(std::string bundle_name, collision_options opts, source_stack &sources,
                     log_sink &log);

    void add_reference(const reference_record &ref);

    void close_over(scanner_registry &registry);

    const asset_manifest &manifest() const noexcept { return m_manifest; }

    // Keyed on the URDF's original filename, so one collision decision shapes both the copy layout and the reference.
    const std::map<std::string, std::string> &rewrites() const noexcept { return m_rewrites; }

    emit_status status() const noexcept { return m_status; }

private:
    emit_status m_status;
    collision_options m_opts;
    source_stack &m_sources;
    std::string m_bundle_name;
    asset_manifest m_manifest;
    detail::showing_log_sink m_log;
    std::map<std::string, std::string> m_uris;
    std::map<std::string, std::string> m_roots;
    std::map<std::string, std::string> m_texts;
    std::unordered_set<std::string> m_children;
    std::map<std::string, std::string> m_rewrites;
    std::map<std::string, std::string> m_destinations;

    std::optional<std::filesystem::path> locate_source(const reference_record &ref);

    std::optional<std::string> resolve_child(const std::string &child, const std::filesystem::path &parent);

    bool lies_beside(const std::string &file, const std::string &ref, const bundle_entry &mesh);

    std::optional<std::string> pkg_dir(const std::string &pkg, const std::filesystem::path &root);

    // A reference's text and a destination in the bundle each stand for one file; a second file is refused.
    bool claim(std::map<std::string, std::string> &holders, const std::string &name, const std::string &file);

    void record(bool is_texture, const std::string &pkg, const std::string &rel,
                const std::filesystem::path &source, const std::string &original);

    void scan_entry(scanner_registry &registry, bundle_entry entry);
};

}

#endif
