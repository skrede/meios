#include "discovery.h"

#include "meios/io/directory_source.h"

#include "meios/diagnostic/level.h"

#include <map>
#include <set>
#include <ranges>
#include <string>
#include <vector>
#include <utility>
#include <optional>
#include <filesystem>
#include <string_view>
#include <system_error>

namespace meios
{

namespace
{

void unreadable(const std::filesystem::path &dir, const std::error_code &ec, log_sink &log)
{
    if(ec != std::errc::permission_denied)
        detail::warn_unreadable(dir, ec, "a ROS package path entry", log);
}

// One directory is open at a time, as os.walk holds one, so a deep tree cannot run the walk out of descriptors.
std::optional<std::vector<std::filesystem::directory_entry>> listing(const std::filesystem::path &dir, log_sink &log)
{
    std::vector<std::filesystem::directory_entry> entries;
    std::error_code ec;
    for(std::filesystem::directory_iterator it(dir, std::filesystem::directory_options::skip_permission_denied, ec), end; !ec && it != end; it.increment(ec))
        entries.push_back(*it);
    if(!ec)
        return entries;
    unreadable(dir, ec, log);
    return std::nullopt;
}

bool first_visit(const std::filesystem::path &dir, std::set<std::filesystem::path> &seen, log_sink &log)
{
    std::error_code ec;
    const std::filesystem::path real = std::filesystem::weakly_canonical(dir, ec);
    if(!ec)
        return seen.insert(real).second;
    unreadable(dir, ec, log);
    return false;
}

// Following a directory link admits a colcon --symlink-install package, which links into a source tree.
bool walked(const std::filesystem::directory_entry &entry)
{
    std::error_code ec;
    return entry.is_directory(ec) && !detail::is_ignored(entry.path());
}

}

void detail::warn_unreadable(const std::filesystem::path &dir, const std::error_code &ec, std::string_view under, log_sink &log)
{
    log.log(level::warn, "could not read the directory \"" + narrow(dir).value_or("?") + "\" under " + std::string(under) + " (" + ec.message() + "); no package below it is listed");
}

// Walked as configured, so a spelled directory is the path a lookup reports, and depth-first in listing order, as os.walk and
// rospack walk, so the first package of a name keeps it; a package is a leaf decided before the visited set, so every name lists it.
void detail::crawl_ros1_root(const std::filesystem::path &root, std::map<std::string, package_base> &out, log_sink &log)
{
    std::error_code ec;
    if(configured_root(root).empty() || !std::filesystem::is_directory(root, ec))
        return;
    std::vector<std::filesystem::path> pending{root};
    std::set<std::filesystem::path> seen;
    while(!pending.empty())
    {
        const std::filesystem::path dir = std::move(pending.back());
        pending.pop_back();
        if(dir != root && listed_package(root, dir, out, log))
            continue;
        const std::optional<std::vector<std::filesystem::directory_entry>> entries = listing(dir, log);
        if(!entries || !first_visit(dir, seen, log))
            continue;
        for(const std::filesystem::directory_entry &entry : std::views::reverse(*entries))
            if(walked(entry))
                pending.push_back(entry.path());
    }
}

}
