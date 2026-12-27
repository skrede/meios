#ifndef HPP_GUARD_MEIOS_SOURCE_ZIP_ZIP_INDEX_H
#define HPP_GUARD_MEIOS_SOURCE_ZIP_ZIP_INDEX_H

#include "zip_reader.h"

#include <map>
#include <string>
#include <vector>
#include <optional>
#include <functional>
#include <string_view>

namespace meios::detail
{

// Keyed by the path below the package, that of a stored folder ending in a slash. A folder is there where any key lies
// below it, stored or not; the package's own is the empty path.
struct zip_package
{
    std::map<std::string, zip_entry, std::less<>> entries;

    bool holds_file(std::string_view path) const;
    bool holds_folder(std::string_view path) const;
};

// The only authority on names: a disk that folds case would answer for a name the archive does not hold.
class zip_index
{
public:
    // The entries have been validated.
    static zip_index by_folder(std::vector<zip_entry> entries);

    std::vector<std::string> packages() const;

    const zip_package *package(std::string_view name) const;

    // Where a requested path leads below its package, walked over the folders the archive holds.
    std::optional<std::string> rest_of(std::string_view package, std::string_view relative) const;

private:
    std::map<std::string, zip_package, std::less<>> m_packages;

    void add(zip_entry entry);
};

}

#endif
