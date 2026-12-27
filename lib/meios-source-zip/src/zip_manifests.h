#ifndef HPP_GUARD_MEIOS_SOURCE_ZIP_ZIP_MANIFESTS_H
#define HPP_GUARD_MEIOS_SOURCE_ZIP_ZIP_MANIFESTS_H

#include "zip_reader.h"
#include "zip_package.h"
#include "zip_validate.h"

#include "meios/source_zip/zip_options.h"

#include "meios/io/manifest_name.h"

#include "meios/expected.h"

#include <string>
#include <vector>
#include <optional>

namespace meios::detail
{

// The folder ends in a slash, and is empty for the archive's root.
struct manifest_package
{
    std::string name;
    std::string folder;
};

// By the stored name of a manifest whose folder is no package. One whose data is damaged has no fault of its own.
struct unlisted_manifest
{
    std::string entry;
    std::optional<manifest_fault> fault;
};

struct zip_manifests
{
    std::vector<manifest_package> packages;
    std::vector<unlisted_manifest> unlisted;
};

// Finds packages as a ros_package_source over the archive's root would, except that only a package.xml makes one and that
// two of one name refuse, where that source keeps the first. Manifests are read in archive order, so the first fault is
// the same on every run.
expected<zip_manifests, entry_refusal> read_manifests(zip_reader &archive, const zip_package &whole, zip_damage damage);

}

#endif
