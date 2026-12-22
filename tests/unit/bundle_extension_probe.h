#ifndef HPP_GUARD_MEIOS_UNIT_BUNDLE_EXTENSION_PROBE_H
#define HPP_GUARD_MEIOS_UNIT_BUNDLE_EXTENSION_PROBE_H

#include <meios/model.h>
#include <meios/bundle.h>

#include <meios/diagnostic/capturing_log_sink.h>

#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <sstream>
#include <utility>

namespace
{

struct written
{
    std::string text;
    meios::emit_status status;
    std::vector<meios::captured_diagnostic> records;
    std::size_t errors;
};

inline meios::model<double> base_robot()
{
    meios::model<double> robot{};
    robot.name = "r";
    meios::link<double> base{};
    base.name = "base_link";
    robot.links.push_back(base);
    return robot;
}

// A material, an inertial, two visuals (the second a mesh), a collision and a revolute joint with limits.
inline meios::model<double> full_robot()
{
    meios::model<double> robot = base_robot();
    meios::material<double> steel{};
    steel.name = "steel";
    robot.materials.push_back(steel);
    meios::link<double> &base = robot.links.front();
    base.body                 = meios::inertial<double>{};
    base.visuals.resize(2);
    base.visuals[1].geom.shape = meios::mesh<double>{"m.stl", meios::vector3<double>{1.0, 1.0, 1.0}, {}};
    base.collisions.resize(1);
    meios::link<double> tool{};
    tool.name = "tool";
    robot.links.push_back(tool);
    meios::joint<double> j1{};
    j1.name   = "j1";
    j1.kind   = meios::joint_kind::revolute;
    j1.parent = "base_link";
    j1.child  = "tool";
    j1.limits = meios::joint_limits<double>{};
    robot.joints.push_back(j1);
    return robot;
}

inline meios::extension_anchor at(meios::extension_owner owner, std::string name, std::uint32_t index = 0, std::string path = "")
{
    return meios::extension_anchor{owner, std::move(name), index, std::move(path)};
}

inline meios::extension element(std::string ns, std::string local, meios::extension_anchor anchor)
{
    meios::extension item{};
    item.kind   = meios::extension_kind::element;
    item.ns     = std::move(ns);
    item.local  = std::move(local);
    item.anchor = std::move(anchor);
    return item;
}

inline meios::extension attribute(std::string ns, std::string local, std::string value, meios::extension_anchor anchor)
{
    meios::extension item = element(std::move(ns), std::move(local), std::move(anchor));
    item.kind             = meios::extension_kind::attribute;
    item.text             = std::move(value);
    return item;
}

inline meios::extension_node node(std::string ns, std::string local)
{
    meios::extension_node item{};
    item.ns    = std::move(ns);
    item.local = std::move(local);
    return item;
}

inline meios::extension_attribute attr(std::string ns, std::string local, std::string value)
{
    return meios::extension_attribute{std::move(ns), std::move(local), std::move(value), {}};
}

inline written write(const meios::model<double> &robot)
{
    meios::log_sink silent;
    meios::capturing_log_sink log(silent);
    std::ostringstream out;
    meios::urdf_writer writer(out, log);
    meios::replay(robot, writer, log);
    return written{out.str(), writer.status().status, log.records(), log.errors()};
}

inline std::size_t coded(const written &result, meios::diagnostic_code code)
{
    std::size_t count = 0;
    for(const meios::captured_diagnostic &record : result.records)
        if(record.code == code)
            ++count;
    return count;
}

inline bool before(const std::string &text, const std::string &first, const std::string &second)
{
    return text.find(first) < text.find(second) && text.find(second) != std::string::npos;
}

}

#endif
