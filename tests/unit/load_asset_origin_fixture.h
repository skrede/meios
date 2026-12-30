#ifndef HPP_GUARD_MEIOS_UNIT_LOAD_ASSET_ORIGIN_FIXTURE_H
#define HPP_GUARD_MEIOS_UNIT_LOAD_ASSET_ORIGIN_FIXTURE_H

#include "xacro_include_tree.h"

#include <meios/urdf.h>

#include <meios/diagnostic/missing_asset.h>

#include <string>
#include <variant>
#include <optional>
#include <filesystem>
#include <string_view>

namespace asset_origin_fixture
{

using load_outcome = meios::expected<meios::load_result, meios::load_error>;

inline std::string mesh(std::string_view filename)
{
    return "<mesh filename=\"" + std::string(filename) + "\"/>";
}

inline std::string visual_of(std::string_view geometry)
{
    return "<visual><geometry>" + std::string(geometry) + "</geometry></visual>";
}

inline std::string link_of(std::string_view name, std::string_view geometry)
{
    return "<link name=\"" + std::string(name) + "\">" + visual_of(geometry) + "</link>";
}

inline std::string joined_to(std::string_view parent, std::string_view child)
{
    const std::string name(child);
    return "<joint name=\"to_" + name + "\" type=\"fixed\"><parent link=\"" + std::string(parent) + "\"/><child link=\"" + name + "\"/></joint>";
}

inline load_outcome load_top(const include_tree::tree &held, std::string_view body)
{
    meios::urdf_load_options opts;
    opts.on_missing = meios::missing_asset::fail;
    return meios::load_urdf(held.write("top.xacro", include_tree::robot(body)), opts);
}

inline std::string under_root(const include_tree::tree &held, const std::optional<std::string> &resolved)
{
    if(!resolved)
        return "unresolved";
    return std::filesystem::path(*resolved).lexically_relative(std::filesystem::canonical(held.root())).generic_string();
}

// The file the first mesh of the named link resolved to, relative to the tree, or why there is none.
inline std::string mesh_of(const include_tree::tree &held, const load_outcome &loaded, std::string_view link)
{
    if(!loaded)
        return "refused: " + loaded.error().message;
    for(const meios::link<> &one : loaded->robot.links)
        if(one.name == link && !one.visuals.empty())
            if(const auto *found = std::get_if<meios::mesh<>>(&one.visuals.front().geom.shape))
                return under_root(held, found->resolved_path);
    return "no mesh";
}

}

#endif
