#ifndef HPP_GUARD_MEIOS_ARCHIVE_ZIP_WRITER_H
#define HPP_GUARD_MEIOS_ARCHIVE_ZIP_WRITER_H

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

// MZ_DEFAULT_LEVEL
inline constexpr int default_zip_compression = 6;

// An entry name with a backslash, a drive letter, a root or a leading .. is refused on every host, since an extractor
// may read it as leaving its target (zip-slip), and so is one naming no file. Each refusal is logged and checking
// continues; write() then reports io_error and leaves no archive, under dry_run too.
class zip_writer
{
public:
    zip_writer(std::filesystem::path archive_path, log_sink &log,
               int compression_level = default_zip_compression);

    emit_result write(std::string_view urdf_name, std::string_view urdf_text,
                      const asset_manifest &manifest, bool dry_run);

private:
    int m_level;
    std::filesystem::path m_archive_path;
    std::reference_wrapper<log_sink> m_log;
};

// dry_run skips the archive write but keeps the manifest planning, so deps and assets report what a bundle touches.
struct zip_request
{
    std::filesystem::path archive_path;
    std::string bundle_name;
    collision_options collisions;
    int compression_level;
    bool dry_run;
};

// Returns the would-be manifest; out carries the status and counts.
asset_manifest bundle_to_zip(const tree<double> &robot, source_stack &sources,
                             scanner_registry &registry, const zip_request &request,
                             emit_result &out, log_sink &log);

asset_manifest bundle_to_zip(const model<double> &robot, source_stack &sources,
                             scanner_registry &registry, const zip_request &request,
                             emit_result &out, log_sink &log);

}

#endif
