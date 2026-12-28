#include "sdf_detail.h"

#include "meios/urdf/asset_uri.h"
#include "meios/urdf/urdf_detail.h"

#include "meios/records/geometry.h"

#include "meios/diagnostic/diagnostic_code.h"

#include <pugixml.hpp>

#include <span>
#include <string>
#include <utility>
#include <optional>

namespace meios::detail
{

namespace
{

std::optional<geometry<double>> read_box(pugi::xml_node node, const sdf_input &in)
{
    double size[3] = {0.0, 0.0, 0.0};
    if(!require_sdf_value(node, "size", size, in))
        return std::nullopt;
    return geometry<double>{box<double>{{size[0], size[1], size[2]}}};
}

std::optional<geometry<double>> read_sphere(pugi::xml_node node, const sdf_input &in)
{
    sphere<double> out{};
    if(!require_sdf_value(node, "radius", std::span(&out.radius, 1), in))
        return std::nullopt;
    return geometry<double>{out};
}

std::optional<geometry<double>> read_cylinder(pugi::xml_node node, const sdf_input &in)
{
    cylinder<double> out{};
    bool ok = require_sdf_value(node, "radius", std::span(&out.radius, 1), in);
    ok      = require_sdf_value(node, "length", std::span(&out.length, 1), in) && ok;
    if(!ok)
        return std::nullopt;
    return geometry<double>{out};
}

std::optional<geometry<double>> read_mesh(pugi::xml_node node, const sdf_input &in)
{
    const std::optional<std::string> uri = require_sdf_text(node, "uri", diagnostic_code::malformed_asset_uri, in);
    double scale[3]                      = {1.0, 1.0, 1.0};
    if(read_sdf_value(node, "scale", scale, in) == sdf_outcome::refused || !uri)
        return std::nullopt;
    mesh<double> out{*uri, {scale[0], scale[1], scale[2]}, std::nullopt};
    resolve_mesh(out, top_level_file(in.ctx), in.ctx, in.at(node.child("uri")));
    return geometry<double>{std::move(out)};
}

}

std::optional<geometry<double>> read_sdf_geometry(pugi::xml_node owner, const sdf_input &in)
{
    const pugi::xml_node node = owner.child("geometry");
    if(const pugi::xml_node shape = node.child("box"))
        return read_box(shape, in);
    if(const pugi::xml_node shape = node.child("sphere"))
        return read_sphere(shape, in);
    if(const pugi::xml_node shape = node.child("cylinder"))
        return read_cylinder(shape, in);
    return read_mesh(node.child("mesh"), in);
}

}
