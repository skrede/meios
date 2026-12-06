#ifndef HPP_GUARD_MEIOS_CORE_IO_PACKAGE_LINK_H
#define HPP_GUARD_MEIOS_CORE_IO_PACKAGE_LINK_H

#include "beside_containment.h"

#include <filesystem>
#include <string_view>

namespace meios::detail
{

// A colcon symlink install links each installed file into its package's sources, so a link out of
// the root is admitted only into the sources of the package it was reached through, as that
// package's own manifest names it.
contained_read_result admit_package_link(const std::filesystem::path &package_directory, std::string_view package, const std::filesystem::path &candidate);

}

#endif
