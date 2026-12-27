#ifndef HPP_GUARD_MEIOS_UNIT_RECORD_LEAVES_H
#define HPP_GUARD_MEIOS_UNIT_RECORD_LEAVES_H

#include "record_leaf_parts.h"

#include <meios/model/model.h>

#include <meios/records/link.h>
#include <meios/records/frame.h>
#include <meios/records/joint.h>
#include <meios/records/visual.h>
#include <meios/records/inertial.h>
#include <meios/records/material.h>
#include <meios/records/collision.h>
#include <meios/records/extension.h>
#include <meios/records/floating_root.h>
#include <meios/records/loop_constraint.h>

#include <string>

// Every member of a model as text, for comparing two loads. Each record is taken apart by all its members, so one that
// gains a member no longer compiles here until the list names it.
namespace record_leaves
{

inline void add(leaves &out, const std::string &at, const meios::mesh<> &item)
{
    const auto &[filename, scale, resolved_path] = item;
    out.push_back({at + ".filename", leaf_kind::reference, filename});
    add(out, at + ".scale", scale);
    add_file(out, at + ".resolved_path", resolved_path);
}

inline void add(leaves &out, const std::string &at, const meios::box<> &item)
{
    const auto &[size] = item;
    add(out, at + ".box.size", size);
}

inline void add(leaves &out, const std::string &at, const meios::cylinder<> &item)
{
    const auto &[radius, length] = item;
    fields(out, at + ".cylinder", {"radius", "length"}, radius, length);
}

inline void add(leaves &out, const std::string &at, const meios::sphere<> &item)
{
    const auto &[radius] = item;
    add(out, at + ".sphere.radius", radius);
}

inline void add(leaves &out, const std::string &at, const meios::geometry<> &item)
{
    const auto &[shape] = item;
    add(out, at + ".shape", shape);
}

inline void add(leaves &out, const std::string &at, const meios::material<> &item)
{
    const auto &[name, color, texture, resolved_texture] = item;
    fields(out, at, {"name", "color"}, name, color);
    out.push_back({at + ".texture", leaf_kind::reference, texture.value_or("absent")});
    add_file(out, at + ".resolved_texture", resolved_texture);
}

inline void add(leaves &out, const std::string &at, const meios::extension_attribute &item)
{
    const auto &[ns, local, value, loc] = item;
    fields(out, at, {"ns", "local", "loc"}, ns, local, loc);
    out.push_back({at + ".value", leaf_kind::foreign, value});
}

inline void add(leaves &out, const std::string &at, const meios::extension_node &item)
{
    const auto &[ns, local, attributes, children, text, loc] = item;
    fields(out, at, {"ns", "local", "attributes", "children", "loc"}, ns, local, attributes, children, loc);
    out.push_back({at + ".text", leaf_kind::foreign, text});
}

inline void add(leaves &out, const std::string &at, const meios::extension_anchor &item)
{
    const auto &[owner, name, index, path] = item;
    fields(out, at, {"owner", "name", "index", "path"}, owner, name, index, path);
}

inline void add(leaves &out, const std::string &at, const meios::extension &item)
{
    const auto &[kind, ns, local, attributes, children, text, loc, anchor] = item;
    fields(out, at, {"kind", "ns", "local", "attributes", "children", "loc", "anchor"}, kind, ns, local, attributes, children, loc, anchor);
    out.push_back({at + ".text", leaf_kind::foreign, text});
}

inline void add(leaves &out, const std::string &at, const meios::visual<> &item)
{
    const auto &[origin, geom, material_ref, material_inline, authored] = item;
    fields(out, at, {"origin", "geom", "material_ref", "material_inline", "authored"}, origin, geom, material_ref, material_inline, authored);
}

inline void add(leaves &out, const std::string &at, const meios::collision<> &item)
{
    const auto &[origin, geom, authored, surf] = item;
    fields(out, at, {"origin", "geom", "authored", "surf"}, origin, geom, authored, surf);
}

inline void add(leaves &out, const std::string &at, const meios::inertial<> &item)
{
    const auto &[origin, mass, tensor, authored] = item;
    fields(out, at, {"origin", "mass", "tensor", "authored"}, origin, mass, tensor, authored);
}

inline void add(leaves &out, const std::string &at, const meios::link<> &item)
{
    const auto &[name, body, visuals, collisions, origin_loc, authored] = item;
    fields(out, at, {"name", "body", "visuals", "collisions", "origin_loc", "authored"}, name, body, visuals, collisions, origin_loc, authored);
}

inline void add(leaves &out, const std::string &at, const meios::joint<> &item)
{
    const auto &[name, kind, parent, child, origin, axis, limits, couple, dyn, safety, calib, closes_loop, origin_loc, authored] = item;
    fields(out, at, {"name", "kind", "parent", "child", "origin", "axis", "limits"}, name, kind, parent, child, origin, axis, limits);
    fields(out, at, {"couple", "dyn", "safety", "calib", "closes_loop", "origin_loc", "authored"}, couple, dyn, safety, calib, closes_loop, origin_loc, authored);
}

inline void add(leaves &out, const std::string &at, const meios::loop_constraint<> &item)
{
    const auto &[parent, child, joint, kind, axis, parent_offset, child_offset] = item;
    fields(out, at, {"parent", "child", "joint", "kind", "axis", "parent_offset", "child_offset"}, parent, child, joint, kind, axis, parent_offset, child_offset);
}

inline void add(leaves &out, const std::string &at, const meios::frame<> &item)
{
    const auto &[name, kind, body, offset, authored, origin_loc] = item;
    fields(out, at, {"name", "kind", "body", "offset", "authored", "origin_loc"}, name, kind, body, offset, authored, origin_loc);
}

inline void add(leaves &out, const std::string &at, const meios::floating_root<> &item)
{
    const auto &[link, initial, authored, origin_loc] = item;
    fields(out, at, {"link", "initial", "authored", "origin_loc"}, link, initial, authored, origin_loc);
}

inline void add(leaves &out, const std::string &at, const meios::robot_topology &item)
{
    const auto &[parent_of, joint_of, roots, order] = item;
    fields(out, at, {"parent_of", "joint_of", "roots", "order"}, parent_of, joint_of, roots, order);
}

inline leaves leaves_of(const meios::model<> &robot)
{
    const auto &[name, version, kind, rotation, links, joints, materials, loops, link_index, joint_index, topo, extensions, frames, floating_roots] = robot;
    leaves out;
    fields(out, "robot", {"name", "version", "kind", "rotation", "links", "joints", "materials"}, name, version, kind, rotation, links, joints, materials);
    fields(out, "robot", {"loops", "link_index", "joint_index", "topo"}, loops, link_index, joint_index, topo);
    fields(out, "robot", {"extensions", "frames", "floating_roots"}, extensions, frames, floating_roots);
    return out;
}

}

#endif
