#ifndef HPP_GUARD_MEIOS_SOURCE_ZIP_ZIP_PACKAGE_H
#define HPP_GUARD_MEIOS_SOURCE_ZIP_ZIP_PACKAGE_H

#include "zip_reader.h"

#include "meios/io/unpacked_tree.h"

#include <map>
#include <string>
#include <vector>
#include <functional>
#include <string_view>

namespace meios::detail
{

// Keyed by the path below the package, that of a stored folder ending in a slash. A folder is there where any key lies
// below it, stored or not; the package's own is the empty path.
struct zip_package
{
    // What the stored names have before the keys: the folder of the package, with its closing slash.
    std::string prefix;
    std::map<std::string, zip_entry, std::less<>> entries;

    bool holds_file(std::string_view path) const;
    bool holds_folder(std::string_view path) const;

    std::vector<unpacked_name> names_in(std::string_view folder) const;

    // What lies below a folder given with its closing slash, keyed from there. An empty folder gives everything.
    zip_package below(std::string_view folder) const;
};

// What an entry's stored name has before the path it has below a folder.
std::string folder_of(const zip_entry &entry, std::string_view below);

// All of an archive as if it were one package. The entries have been validated.
zip_package whole_archive(std::vector<zip_entry> entries);

}

#endif
