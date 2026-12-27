#ifndef HPP_GUARD_MEIOS_SOURCE_ZIP_ZIP_INDEX_H
#define HPP_GUARD_MEIOS_SOURCE_ZIP_ZIP_INDEX_H

#include "zip_reader.h"

#include "meios/io/entry_name.h"

#include "meios/expected.h"

#include <map>
#include <set>
#include <string>
#include <vector>
#include <optional>
#include <functional>
#include <string_view>

namespace meios::detail
{

// Keyed by the path below the package; the package's own folder is the empty one.
struct zip_package
{
    std::set<std::string, std::less<>> folders;
    std::map<std::string, zip_entry, std::less<>> files;
};

struct misnamed_entry
{
    std::string name;
    entry_name_fault fault;
};

// The only authority on names: a disk that folds case would answer for a name the archive does not hold.
class zip_index
{
public:
    static expected<zip_index, misnamed_entry> by_folder(std::vector<zip_entry> entries);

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
