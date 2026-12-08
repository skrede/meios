#include "meios/ros/ros_package_source.h"

#include "meios/io/directory_source.h"

#include "meios/diagnostic/level.h"

#include <pugixml.hpp>

#include <set>
#include <cctype>
#include <utility>
#include <optional>
#include <string_view>
#include <system_error>

namespace meios
{

namespace
{

std::string trimmed(std::string text)
{
    auto is_space = [](char c) { return std::isspace(static_cast<unsigned char>(c)) != 0; };
    while(!text.empty() && is_space(text.front()))
        text.erase(text.begin());
    while(!text.empty() && is_space(text.back()))
        text.pop_back();
    return text;
}

std::filesystem::path package_manifest(const std::filesystem::path &dir)
{
    std::error_code ec;
    if(std::filesystem::is_regular_file(dir / "package.xml", ec))
        return dir / "package.xml";
    if(std::filesystem::is_regular_file(dir / "manifest.xml", ec))
        return dir / "manifest.xml";
    return {};
}

// MSVC's narrow conversion throws for a character the active code page cannot spell, and a package name turns back into a
// path through that same code page, so a name with no narrow spelling could never be looked up.
std::optional<std::string> narrow(const std::filesystem::path &path)
{
    try
    {
        return path.string();
    }
    catch(const std::system_error &)
    {
        return std::nullopt;
    }
}

std::string unspellable(log_sink &log, std::string_view what, const std::filesystem::path &where)
{
    log.log(level::warn, std::string(what) + " under \"" + narrow(where).value_or("?") + "\" is not listed: the active code page cannot spell its name");
    return {};
}

std::string element_name(const pugi::xml_document &doc, const std::filesystem::path &manifest, log_sink &log)
{
    std::string name = trimmed(doc.document_element().child("name").text().as_string());
    if(name.empty())
        log.log(level::warn, "the ROS package manifest \"" + narrow(manifest).value_or("?") + "\" holds no <name>; its directory is not listed");
    return name;
}

// rospack and rospkg name a package found by its manifest.xml after its directory as reached, and read a <name> only from a package.xml.
std::string package_name(const std::filesystem::path &manifest, log_sink &log)
{
    pugi::xml_document doc;
    if(!doc.load_file(manifest.c_str()))
    {
        log.log(level::warn, "could not parse the ROS package manifest \"" + narrow(manifest).value_or("?") + "\"; its directory is not listed");
        return {};
    }
    if(manifest.filename() != "manifest.xml")
        return element_name(doc, manifest, log);
    if(std::optional<std::string> name = narrow(manifest.parent_path().filename()))
        return *name;
    return unspellable(log, "a ROS package directory", manifest.parent_path().parent_path());
}

bool is_ignored(const std::filesystem::path &dir)
{
    std::error_code ec;
    return std::filesystem::exists(dir / "CATKIN_IGNORE", ec);
}

std::filesystem::recursive_directory_iterator crawl_iterator(
    const std::filesystem::path &root, std::error_code &ec)
{
    // Following links admits a colcon --symlink-install package, which links into a source tree.
    const std::filesystem::directory_options options =
        std::filesystem::directory_options::skip_permission_denied
        | std::filesystem::directory_options::follow_directory_symlink;
    return std::filesystem::recursive_directory_iterator(root, options, ec);
}

bool listed_package(const std::filesystem::path &root, const std::filesystem::path &dir, std::map<std::string, detail::package_base> &out, log_sink &log)
{
    const std::filesystem::path manifest = package_manifest(dir);
    if(manifest.empty())
        return false;
    if(std::string name = package_name(manifest, log); !name.empty())
        out.emplace(std::move(name), detail::package_base{detail::configured_root(root), detail::configured_root(dir), dir});
    return true;
}

// The root is walked as it was configured, so a package's spelled directory is the path a ROS package lookup reports.
// A package directory is never entered, so it is listed under every name the walk reaches it by, as rospack and rospkg
// list it, before the canonical visited set (which only keeps a link cycle among the other directories finite) is consulted.
void crawl_ros1_root(const std::filesystem::path &root,
                     std::map<std::string, detail::package_base> &out, log_sink &log)
{
    // An entry that is itself a package is listed as rospack and rospkg list it; an empty one would probe the working directory.
    if(!detail::configured_root(root).empty())
        listed_package(root, root, out, log);
    std::error_code ec;
    std::filesystem::recursive_directory_iterator it = crawl_iterator(root, ec);
    const std::filesystem::recursive_directory_iterator end;
    std::set<std::filesystem::path> seen;
    for(; !ec && it != end; it.increment(ec))
    {
        std::error_code probe;
        const std::filesystem::path real = std::filesystem::weakly_canonical(it->path(), probe);
        const bool walked                = !probe && it->is_directory(probe) && !is_ignored(it->path());
        if(!walked || listed_package(root, it->path(), out, log) || !seen.insert(real).second)
            it.disable_recursion_pending();
    }
}

// An empty prefix joined with "share" is a relative path, and a relative index path is listed
// against the process working directory rather than against a root the caller named.
void read_ament_prefix(const std::filesystem::path &prefix, std::map<std::string, detail::package_base> &out, log_sink &log)
{
    const std::filesystem::path located = detail::configured_root(prefix);
    if(located.empty())
        return;
    const std::filesystem::path index = located / "share" / "ament_index" / "resource_index" / "packages";
    std::error_code ec;
    for(std::filesystem::directory_iterator it(index, ec), end; !ec && it != end; it.increment(ec))
    {
        const std::filesystem::path name = it->path().filename();
        if(std::optional<std::string> spelled = narrow(name))
            out.emplace(std::move(*spelled), detail::package_base{located / "share", located / "share" / name, prefix / "share" / name});
        else
            unspellable(log, "an ament index entry", index);
    }
}

}

std::map<std::string, detail::package_base> detail::discover_packages(
    const std::vector<std::filesystem::path> &ros1_roots,
    const std::vector<std::filesystem::path> &ament_prefixes, log_sink &log)
{
    std::map<std::string, package_base> bases;
    for(const std::filesystem::path &prefix : ament_prefixes)
        read_ament_prefix(prefix, bases, log);
    for(const std::filesystem::path &root : ros1_roots)
        crawl_ros1_root(root, bases, log);
    return bases;
}

}
