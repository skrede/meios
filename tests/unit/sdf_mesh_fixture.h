#ifndef HPP_GUARD_MEIOS_UNIT_SDF_MESH_FIXTURE_H
#define HPP_GUARD_MEIOS_UNIT_SDF_MESH_FIXTURE_H

#include "sdf_fixture.h"
#include "xacro_include_tree.h"

#include <meios/urdf.h>
#include <meios/xacro.h>

#include <string>
#include <variant>
#include <optional>
#include <filesystem>
#include <system_error>

namespace
{

const std::string solid = "solid a\nendsolid a\n";

// The mesh begins on line 2.
inline std::string meshed(const std::string &body)
{
    return in_link("<visual name=\"shell\"><geometry>\n<mesh>" + body + "</mesh></geometry></visual>");
}

inline std::string by_uri(const std::string &uri)
{
    return meshed("<uri>" + uri + "</uri>");
}

// The same reference in a URDF document, read with the same settings into the same recorder.
inline sdf_reading read_urdf_mesh(const std::string &filename, const sdf_setup &setup)
{
    meios::log_sink silent;
    meios::capturing_log_sink log(silent);
    meios::source_stack own;
    meios::core_evaluator eval;
    meios::parse_context context{setup.sources ? setup.sources->get() : own,
                                 eval,
                                 log,
                                 setup.on_missing,
                                 meios::topology_policy::warn,
                                 meios::material_policy::warn,
                                 setup.strict,
                                 setup.document,
                                 meios::completeness::none,
                                 setup.package_roots,
                                 {},
                                 std::nullopt};
    sdf_recorder sink;
    meios::basic_parser<meios::urdf_reader> parser(context);
    parser.parse("<robot name=\"arm\"><link name=\"base\"><visual><geometry>\n<mesh filename=\"" + filename + "\"/></geometry></visual></link></robot>", sink);
    return {sink, log.errors(0), meios::claims_from(log.records()) & ~context.withheld, log.records()};
}

inline std::optional<meios::mesh<double>> only_mesh(const sdf_reading &out)
{
    if(out.sink.links.size() != 1 || out.sink.links.front().visuals.size() != 1)
        return std::nullopt;
    const auto *shape = std::get_if<meios::mesh<double>>(&out.sink.links.front().visuals.front().geom.shape);
    return shape != nullptr ? std::optional(*shape) : std::nullopt;
}

inline bool resolves_to(const sdf_reading &out, const std::filesystem::path &expected)
{
    const std::optional<meios::mesh<double>> shape = only_mesh(out);
    std::error_code error;
    return shape && shape->resolved_path && std::filesystem::equivalent(*shape->resolved_path, expected, error);
}

}

#endif
