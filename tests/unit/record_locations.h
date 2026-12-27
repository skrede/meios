#ifndef HPP_GUARD_MEIOS_UNIT_RECORD_LOCATIONS_H
#define HPP_GUARD_MEIOS_UNIT_RECORD_LOCATIONS_H

#include <meios/model/model.h>

#include <meios/records/link.h>
#include <meios/records/frame.h>
#include <meios/records/joint.h>
#include <meios/records/visual.h>
#include <meios/records/inertial.h>
#include <meios/records/material.h>
#include <meios/records/collision.h>
#include <meios/records/extension.h>
#include <meios/records/robot_info.h>
#include <meios/records/authored_pose.h>
#include <meios/records/floating_root.h>
#include <meios/records/loop_constraint.h>

#include <meios/diagnostic/source_location.h>

#include <string>
#include <vector>
#include <optional>

// Every location a delivered record can hold. Each record is taken apart by all its members, so one that gains a member
// no longer compiles here until this list says whether the member holds a location.
namespace record_locations
{

struct named_location
{
    std::string member;
    meios::source_location at;
};

using locations = std::vector<named_location>;

inline void add(locations &out, const std::string &member, const std::optional<meios::source_location> &at)
{
    if(at)
        out.push_back({member, *at});
}

inline void add(locations &out, const std::string &member, const std::optional<meios::authored_pose<>> &pose)
{
    if(!pose)
        return;
    const auto &[relative_to, translation, rotation, degrees, loc] = *pose;
    out.push_back({member, loc});
}

inline void add(locations &out, const std::string &member, const std::vector<meios::extension_attribute> &attributes)
{
    for(const auto &[ns, local, value, loc] : attributes)
        out.push_back({member, loc});
}

inline void add(locations &out, const std::string &member, const std::vector<meios::extension_node> &nodes)
{
    for(const auto &[ns, local, attributes, children, text, loc] : nodes)
    {
        out.push_back({member, loc});
        add(out, member + " attribute", attributes);
        add(out, member + " child", children);
    }
}

inline void add(locations &out, const meios::extension &item)
{
    const auto &[kind, ns, local, attributes, children, text, loc, anchor] = item;
    out.push_back({"extension", loc});
    add(out, "extension attribute", attributes);
    add(out, "extension child", children);
}

inline void add(locations &out, const meios::link<> &item)
{
    const auto &[name, body, visuals, collisions, origin_loc, authored] = item;
    add(out, "link origin_loc", origin_loc);
    add(out, "link authored", authored);
    if(body)
    {
        const auto &[origin, mass, tensor, pose] = *body;
        add(out, "inertial authored", pose);
    }
    for(const auto &[origin, geom, material_ref, material_inline, pose] : visuals)
        add(out, "visual authored", pose);
    for(const auto &[origin, geom, pose, surf] : collisions)
        add(out, "collision authored", pose);
}

inline void add(locations &out, const meios::joint<> &item)
{
    const auto &[name, kind, parent, child, origin, axis, limits, couple, dyn, safety, calib, closes_loop, origin_loc, authored] = item;
    add(out, "joint origin_loc", origin_loc);
    add(out, "joint authored", authored);
}

inline void add(locations &out, const meios::frame<> &item)
{
    const auto &[name, kind, body, offset, authored, origin_loc] = item;
    add(out, "frame origin_loc", origin_loc);
    add(out, "frame authored", authored);
}

inline void add(locations &out, const meios::floating_root<> &item)
{
    const auto &[link, initial, authored, origin_loc] = item;
    add(out, "floating root origin_loc", origin_loc);
    add(out, "floating root authored", authored);
}

inline void add(locations &, const meios::material<> &item)
{
    [[maybe_unused]] const auto &[name, color, texture, resolved_texture] = item;
}

inline void add(locations &, const meios::loop_constraint<> &item)
{
    [[maybe_unused]] const auto &[parent, child, joint, kind, axis, parent_offset, child_offset] = item;
}

inline locations located(const meios::model<> &robot)
{
    const auto &[name, version, kind, rotation, links, joints, materials, loops, link_index, joint_index, topo, extensions, frames, floating_roots] = robot;
    locations out;
    const auto each = [&out](const auto &items)
    {
        for(const auto &item : items)
            add(out, item);
    };
    each(links);
    each(joints);
    each(materials);
    each(loops);
    each(extensions);
    each(frames);
    each(floating_roots);
    return out;
}

// A sink of a caller's own, keeping what it was handed.
struct gathering_sink
{
    meios::model<> kept;

    void on_robot(const meios::robot_info &robot)
    {
        kept.name = robot.name;
    }

    void on_material(const meios::material<> &item)
    {
        kept.materials.push_back(item);
    }

    void on_link(const meios::link<> &item)
    {
        kept.links.push_back(item);
    }

    void on_joint(const meios::joint<> &item)
    {
        kept.joints.push_back(item);
    }

    void finish()
    {
    }
};

// Takes the optional records too.
struct complete_sink : gathering_sink
{
    void on_frame(const meios::frame<> &item)
    {
        kept.frames.push_back(item);
    }

    void on_extension(const meios::extension &item)
    {
        kept.extensions.push_back(item);
    }

    void on_floating_root(const meios::floating_root<> &item)
    {
        kept.floating_roots.push_back(item);
    }
};

}

#endif
