#include "discovery.h"

#include "meios/ros/ros_package_source.h"

#include "meios/io/manifest_name.h"
#include "meios/io/directory_source.h"

#include "meios/expected.h"

#include "meios/diagnostic/level.h"

#include <map>
#include <string>
#include <vector>
#include <fstream>
#include <sstream>
#include <utility>
#include <optional>
#include <string_view>
#include <system_error>

namespace meios
{

namespace
{

std::filesystem::path package_manifest(const std::filesystem::path &dir)
{
    std::error_code ec;
    if(std::filesystem::is_regular_file(dir / "package.xml", ec))
        return dir / "package.xml";
    if(std::filesystem::is_regular_file(dir / "manifest.xml", ec))
        return dir / "manifest.xml";
    return {};
}

std::string unspellable(log_sink &log, std::string_view what, const std::filesystem::path &where)
{
    log.log(level::warn, std::string(what) + " under \"" + detail::narrow(where).value_or("?") + "\" is not listed: the active code page cannot spell its name");
    return {};
}

// Empty where the file cannot be read, which then counts as one that does not parse.
std::string manifest_bytes(const std::filesystem::path &manifest)
{
    std::ifstream in(manifest, std::ios::binary);
    std::ostringstream bytes;
    bytes << in.rdbuf();
    return bytes ? bytes.str() : std::string();
}

std::string unnamed(detail::manifest_fault fault, const std::filesystem::path &manifest, log_sink &log)
{
    const std::string shown = '"' + detail::narrow(manifest).value_or("?") + '"';
    if(fault == detail::manifest_fault::unparsed)
        log.log(level::warn, "could not parse the ROS package manifest " + shown + "; its directory is not listed");
    else
        log.log(level::warn, "the ROS package manifest " + shown + " holds no <name>; its directory is not listed");
    return {};
}

// A package found by its manifest.xml is named after its directory, as rospkg names it; a <name> is read only from a package.xml.
std::string package_name(const std::filesystem::path &manifest, const std::filesystem::path &directory, log_sink &log)
{
    const expected<std::string, detail::manifest_fault> name = detail::manifest_name(manifest_bytes(manifest));
    if(!name && name.error() == detail::manifest_fault::unparsed)
        return unnamed(name.error(), manifest, log);
    if(manifest.filename() == "manifest.xml")
        return detail::directory_name(directory, log);
    return name ? *name : unnamed(name.error(), manifest, log);
}

// rospkg's os.path.abspath collapses "." and ".." textually, so an entry spelled "." or "x/.." is read and named at the
// directory its text leads to, wherever a link in it leads.
std::filesystem::path lexical_directory(const std::filesystem::path &dir)
{
    std::filesystem::path named = detail::absolute_base(dir).lexically_normal();
    if(named.filename().empty())
        named = named.parent_path();
    return named;
}

// rospkg records the entry itself under its absolute path, so a find under an entry spelled "." cannot read as a path beside the
// including document. The entry is read where its text leads, as rospkg reads it, while the walk below it goes where the OS
// resolves it; unlike rospkg, the walk below a listed entry goes on.
void listed_entry(const std::filesystem::path &root, std::map<std::string, detail::package_base> &out, log_sink &log)
{
    const std::filesystem::path located = lexical_directory(root);
    if(located.empty() || detail::is_ignored(located))
        return;
    const std::filesystem::path manifest = package_manifest(located);
    if(manifest.empty())
        return;
    if(std::string name = package_name(manifest, root, log); !name.empty())
        out.emplace(std::move(name), detail::package_base{located, located, located});
}

// ament_index lists only a regular file whose name does not begin with a dot, so a dangling marker names no package.
bool indexed(const std::filesystem::directory_entry &marker)
{
    std::error_code ec;
    return marker.is_regular_file(ec) && !marker.path().filename().native().starts_with(std::filesystem::path::value_type{'.'});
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
        if(!indexed(*it))
            continue;
        if(std::optional<std::string> spelled = detail::narrow(name))
            out.emplace(std::move(*spelled), detail::package_base{located / "share", located / "share" / name, prefix / "share" / name});
        else
            unspellable(log, "an ament index entry", index);
    }
    if(ec && ec != std::errc::no_such_file_or_directory)
        detail::warn_unreadable(index, ec, "an ament prefix", log);
}

}

// MSVC's narrow conversion throws for a character the active code page cannot spell, and a package name turns back into a
// path through that same code page, so a name with no narrow spelling could never be looked up.
std::optional<std::string> detail::narrow(const std::filesystem::path &path)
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

std::string detail::directory_name(const std::filesystem::path &directory, log_sink &log)
{
    const std::filesystem::path named = lexical_directory(directory);
    if(named.filename().empty())
    {
        log.log(level::warn, "the ROS package directory \"" + narrow(directory).value_or("?") + "\" has no name of its own; it is not listed");
        return {};
    }
    if(std::optional<std::string> name = narrow(named.filename()))
        return *name;
    return unspellable(log, "a ROS package directory", named.parent_path());
}

bool detail::is_ignored(const std::filesystem::path &dir)
{
    std::error_code ec;
    return std::filesystem::is_regular_file(dir / "CATKIN_IGNORE", ec);
}

bool detail::listed_package(const std::filesystem::path &root, const std::filesystem::path &dir, std::map<std::string, package_base> &out, log_sink &log)
{
    const std::filesystem::path manifest = package_manifest(dir);
    if(manifest.empty())
        return false;
    if(std::string name = package_name(manifest, dir, log); !name.empty())
        out.emplace(std::move(name), package_base{configured_root(root), configured_root(dir), dir});
    return true;
}

std::map<std::string, detail::package_base> detail::discover_packages(
    const std::vector<std::filesystem::path> &ros1_roots,
    const std::vector<std::filesystem::path> &ament_prefixes, log_sink &log)
{
    std::map<std::string, package_base> bases;
    for(const std::filesystem::path &prefix : ament_prefixes)
        read_ament_prefix(prefix, bases, log);
    for(const std::filesystem::path &root : ros1_roots)
    {
        listed_entry(root, bases, log);
        crawl_ros1_root(root, bases, log);
    }
    return bases;
}

}
