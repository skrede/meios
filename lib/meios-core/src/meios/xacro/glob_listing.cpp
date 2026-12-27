#include "glob_listing.h"

#include "meios/io/entry_name.h"

#include <string>
#include <vector>
#include <utility>
#include <optional>
#include <algorithm>
#include <filesystem>
#include <functional>
#include <system_error>

namespace meios::detail
{

namespace
{

bool visit_disk(const std::filesystem::path &folder, const glob_listing::visit_cb &visitor_cb)
{
    std::error_code error;
    for(std::filesystem::directory_iterator it(folder, error), end; !error && it != end; it.increment(error))
    {
        const auto is_folder = [&it]
        {
            std::error_code unknown;
            return it->is_directory(unknown);
        };
        if(!visitor_cb(it->path().filename(), is_folder))
            return false;
    }
    return true;
}

}

glob_listing::glob_listing(std::filesystem::path base, unpacked_trees trees, glob_case on_disk)
        : m_on_disk(on_disk)
        , m_trees(std::move(trees))
        , m_base(std::move(base))
{
}

bool glob_listing::holds(const std::string &spelling) const
{
    const std::filesystem::path path = m_base / spelling;
    if(const std::optional<unpacked_kind> kind = kind_in(m_trees, path))
        return *kind != unpacked_kind::missing;
    std::error_code error;
    return std::filesystem::exists(std::filesystem::symlink_status(path, error));
}

bool glob_listing::visit(const std::string &folder, const visit_cb &visitor_cb) const
{
    const std::filesystem::path path                      = m_base / folder;
    const std::optional<std::vector<unpacked_name>> names = names_in(m_trees, path);
    if(!names)
        return visit_disk(path, visitor_cb);
    return std::ranges::all_of(*names, [&visitor_cb](const unpacked_name &one) { return visitor_cb(entry_path(one.name), [&one] { return one.folder; }); });
}

glob_case glob_listing::case_in(const std::string &folder) const
{
    return kind_in(m_trees, m_base / folder) ? glob_case::exact : m_on_disk;
}

}
