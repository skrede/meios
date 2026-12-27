#ifndef HPP_GUARD_MEIOS_IO_UNPACKED_TREE_H
#define HPP_GUARD_MEIOS_IO_UNPACKED_TREE_H

#include "meios/expected.h"

#include "meios/diagnostic/operation_failure.h"

#include <string>
#include <vector>
#include <cstdint>
#include <filesystem>
#include <string_view>

namespace meios::detail
{

// The directory of its own scratch directory a layer unpacks into. A layer serving bytes puts its packages' directories in
// the same place, so the name is one no package is likely to have: an unpacked path is told by its text alone.
inline constexpr std::string_view unpacked_tree_dir = "meios-zip";

enum class unpacked_kind : std::uint8_t
{
    missing,
    directory,
    file,
};

struct unpacked_name
{
    std::string name;
    bool folder;
};

// The directory a layer unpacks its packages into, answered for by the layer's own index: the disk may fold the case of
// a name, and does not hold a package nothing asked for yet. A path below the root is given as UTF-8, its package first,
// with `/` between elements.
class unpacked_tree
{
public:
    unpacked_tree()                                 = default;
    unpacked_tree(const unpacked_tree &)            = delete;
    unpacked_tree &operator=(const unpacked_tree &) = delete;
    virtual ~unpacked_tree()                        = default;

    // Canonical.
    virtual const std::filesystem::path &root() const = 0;

    // Unpacks every package the path enters before answering, and fails where one cannot be unpacked. A `..` steps out
    // of a folder the index holds and of nothing else.
    virtual expected<unpacked_kind, operation_failure> at(std::string_view rest) = 0;

    // As the index alone tells it, unpacking nothing: a file there may still fail to unpack.
    virtual unpacked_kind kind_of(std::string_view rest) const = 0;

    // The names in one folder, unpacking nothing.
    virtual std::vector<unpacked_name> listed(std::string_view rest) const = 0;

    // The path as a diagnostic names it; the archive alone for the root.
    virtual std::string shown(std::string_view rest) const = 0;
};

}

#endif
