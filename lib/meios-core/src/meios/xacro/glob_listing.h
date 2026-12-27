#ifndef HPP_GUARD_MEIOS_XACRO_GLOB_LISTING_H
#define HPP_GUARD_MEIOS_XACRO_GLOB_LISTING_H

#include "meios/io/unpacked_lookup.h"

#include <string>
#include <filesystem>
#include <functional>

namespace meios::detail
{

// The folders a pattern is walked through, spelled relative to one base. One in an unpacked tree is answered for by the
// tree's index, so a file that could not be unpacked is seen, and any other by the disk.
class glob_listing
{
public:
    // Handed a name and what tells whether it is a folder, links followed; answers whether to go on.
    using visit_cb = std::function<bool(const std::filesystem::path &, const std::function<bool()> &)>;

    glob_listing(std::filesystem::path base, unpacked_trees trees);

    bool holds(const std::string &spelling) const;

    // False where the visitor ended it. Nothing is visited in what is no folder.
    bool visit(const std::string &folder, const visit_cb &visitor_cb) const;

private:
    unpacked_trees m_trees;
    std::filesystem::path m_base;
};

}

#endif
