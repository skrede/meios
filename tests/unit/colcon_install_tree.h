#ifndef HPP_GUARD_MEIOS_UNIT_COLCON_INSTALL_TREE_H
#define HPP_GUARD_MEIOS_UNIT_COLCON_INSTALL_TREE_H

#include "xacro_include_tree.h"

#include <string>
#include <vector>
#include <utility>
#include <filesystem>
#include <string_view>
#include <system_error>

// The layout a `colcon build --symlink-install` of ament_cmake packages leaves: real directories
// holding one absolute link per installed file, the manifest included, into the package's sources.
namespace colcon_install
{

using files    = std::vector<std::pair<std::string, std::string>>;
using packages = std::vector<std::pair<std::string, files>>;

inline std::filesystem::path sources(const include_tree::tree &held, const std::string &name)
{
    return held.root() / "src" / name;
}

inline std::string manifest(std::string_view name)
{
    return "<?xml version=\"1.0\"?>\n<package format=\"3\">\n  <name>" + std::string(name) + "</name>\n</package>\n";
}

inline bool link_file(const std::filesystem::path &target, const std::filesystem::path &link)
{
    std::filesystem::create_directories(link.parent_path());
    return include_tree::linked(target, link);
}

inline bool link_directory(const std::filesystem::path &target, const std::filesystem::path &link)
{
    std::error_code ec;
    std::filesystem::create_directories(link.parent_path());
    std::filesystem::create_directory_symlink(target, link, ec);
    return !ec;
}

inline bool install_package(const include_tree::tree &held, const std::filesystem::path &share, const std::string &name, const files &written)
{
    held.write("src/" + name + "/package.xml", manifest(name));
    const std::filesystem::path marker = held.write("build/" + name + "/ament_cmake_index/share/ament_index/resource_index/packages/" + name, "");
    bool made = link_file(sources(held, name) / "package.xml", share / name / "package.xml") && link_file(marker, share / "ament_index/resource_index/packages" / name);
    for(const std::pair<std::string, std::string> &file : written)
        made = made && link_file(held.write("src/" + name + "/" + file.first, file.second), share / name / file.first);
    return made;
}

// Returns the shared `install/share`, or an empty path where this host cannot make a link.
inline std::filesystem::path merged(const include_tree::tree &held, const packages &installed)
{
    const std::filesystem::path share = held.root() / "install" / "share";
    for(const std::pair<std::string, files> &package : installed)
        if(!install_package(held, share, package.first, package.second))
            return {};
    return share;
}

// Returns `install`, holding one prefix per package, or an empty path where this host cannot make a link.
inline std::filesystem::path isolated(const include_tree::tree &held, const packages &installed)
{
    for(const std::pair<std::string, files> &package : installed)
        if(!install_package(held, held.root() / "install" / package.first / "share", package.first, package.second))
            return {};
    return held.root() / "install";
}

inline bool generated(const include_tree::tree &held, const std::filesystem::path &share, const std::string &name, const std::string &relative, std::string_view text)
{
    const std::filesystem::path output = held.write("build/" + name + "/" + std::filesystem::path(relative).filename().string(), text);
    return link_file(output, share / name / relative);
}

}

#endif
