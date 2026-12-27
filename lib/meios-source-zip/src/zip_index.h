#ifndef HPP_GUARD_MEIOS_SOURCE_ZIP_ZIP_INDEX_H
#define HPP_GUARD_MEIOS_SOURCE_ZIP_ZIP_INDEX_H

#include "zip_reader.h"
#include "zip_package.h"
#include "zip_validate.h"
#include "zip_manifests.h"

#include "meios/source_zip/zip_layout.h"

#include "meios/expected.h"

#include <map>
#include <string>
#include <vector>
#include <optional>
#include <functional>
#include <string_view>

namespace meios::detail
{

// The only authority on names: a disk that folds case would answer for a name the archive does not hold.
class zip_index
{
public:
    // The entries are the archive's, validated. Only a layout by manifest reads the data of any.
    static expected<zip_index, entry_refusal> read(zip_reader &archive, std::vector<zip_entry> entries, const zip_layout &layout);

    std::vector<std::string> packages() const;

    const zip_package *package(std::string_view name) const;

    const std::vector<unlisted_manifest> &unlisted() const;

    // Where a requested path leads below its package, walked over the folders the archive holds.
    std::optional<std::string> rest_of(std::string_view package, std::string_view relative) const;

private:
    std::vector<unlisted_manifest> m_unlisted;
    std::map<std::string, zip_package, std::less<>> m_packages;

    static expected<zip_index, entry_refusal> by_folder(const zip_package &whole, std::string_view inner);
    static expected<zip_index, entry_refusal> one_package(const zip_package &whole, const std::string &name, std::string_view inner);
    static expected<zip_index, entry_refusal> by_manifest(zip_reader &archive, const zip_package &whole);
};

}

#endif
