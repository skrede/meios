#ifndef HPP_GUARD_MEIOS_BUNDLE_PACKAGE_WRITER_H
#define HPP_GUARD_MEIOS_BUNDLE_PACKAGE_WRITER_H

#include "meios/bundle/result.h"
#include "meios/bundle/manifest.h"

#include "meios/model/tree.h"
#include "meios/model/model.h"

#include "meios/diagnostic/log_sink.h"

#include <string>
#include <functional>
#include <filesystem>
#include <string_view>

namespace meios
{

// Every destination is confined to the root; one that escapes is rejected with a located diagnostic and nothing is
// written. Under dry_run it writes nothing and only tallies what a write would touch.
class package_writer
{
public:
    package_writer(std::filesystem::path root, log_sink &log);

    emit_result write(std::string_view urdf_name, std::string_view urdf_text,
                      const asset_manifest &manifest, bool dry_run);

private:
    std::filesystem::path m_root;
    std::reference_wrapper<log_sink> m_log;

    bool copy_entry(const bundle_entry &entry, bool dry_run);

    bool write_urdf(std::string_view urdf_name, std::string_view urdf_text, bool dry_run);
};

// The bundle name is required, never derived; dry_run suppresses the disk mutations, so deps and assets still report.
struct folder_request
{
    std::filesystem::path root;
    std::string bundle_name;
    collision_options collisions;
    bool dry_run;
};

// Returns the would-be manifest, entries and unresolved list; out carries the status and counts.
asset_manifest bundle_to_folder(const tree<double> &robot, source_stack &sources,
                                scanner_registry &registry, const folder_request &request,
                                emit_result &out, log_sink &log);

asset_manifest bundle_to_folder(const model<double> &robot, source_stack &sources,
                                scanner_registry &registry, const folder_request &request,
                                emit_result &out, log_sink &log);

}

#endif
