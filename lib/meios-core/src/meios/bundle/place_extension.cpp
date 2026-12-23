#include "writer_detail.h"
#include "extension_detail.h"

#include "meios/records/extension.h"

#include <pugixml.hpp>

#include <string>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace meios::detail
{

namespace
{

pugi::xml_node named(pugi::xml_node robot, const char *element, const std::string &name)
{
    return robot.find_child_by_attribute(element, "name", name.c_str());
}

pugi::xml_node nth(pugi::xml_node link, const char *element, std::uint32_t index)
{
    pugi::xml_node node = link.child(element);
    for(std::uint32_t at = 0; node && at < index; ++at)
        node = node.next_sibling(element);
    return node;
}

pugi::xml_node owner_element(pugi::xml_node robot, const extension_anchor &anchor)
{
    switch(anchor.owner)
    {
        case extension_owner::robot:
            return robot;
        case extension_owner::material:
            return named(robot, "material", anchor.name);
        case extension_owner::link:
            return named(robot, "link", anchor.name);
        case extension_owner::joint:
            return named(robot, "joint", anchor.name);
        case extension_owner::visual:
            return nth(named(robot, "link", anchor.name), "visual", anchor.index);
        case extension_owner::collision:
            return nth(named(robot, "link", anchor.name), "collision", anchor.index);
        case extension_owner::inertial:
            return named(robot, "link", anchor.name).child("inertial");
        case extension_owner::frame:
            return {};
    }
    return {};
}

pugi::xml_node walk_path(pugi::xml_node node, std::string_view path)
{
    if(path.empty())
        return node;
    std::size_t from = 0;
    for(std::size_t cut = path.find('/'); node; cut = path.find('/', from))
    {
        const std::string step(path.substr(from, cut - from));
        node = step.empty() ? pugi::xml_node() : node.child(step.c_str());
        if(cut == std::string_view::npos)
            break;
        from = cut + 1;
    }
    return node;
}

// The written children of a robot or a link are records of their own, and a load lifts an inline material that has a
// name and a color or a texture out of its visual; what such an element holds is anchored to that record.
bool leads_to_owner(pugi::xml_node owner, const extension_anchor &anchor)
{
    if(anchor.owner == extension_owner::robot || anchor.owner == extension_owner::link)
        return !anchor.path.empty();
    const std::string_view path = anchor.path;
    if(anchor.owner != extension_owner::visual || path.substr(0, path.find('/')) != "material")
        return false;
    const pugi::xml_node material = owner.child("material");
    return *material.attribute("name").value() != '\0' && (material.child("color") || material.child("texture"));
}

// The only standard element written for an extension: a fixed or floating joint has no <axis> of its own, and its
// record still holds one.
pugi::xml_node add_axis(pugi::xml_node joint, const extension_anchor &anchor, const axis_map &axes)
{
    if(anchor.owner != extension_owner::joint || anchor.path != "axis")
        return {};
    const auto axis = axes.find(anchor.name);
    if(axis == axes.end())
        return {};
    pugi::xml_node node = joint.insert_child_after("axis", joint.child("origin"));
    node.append_attribute("xyz").set_value(xyz_string(axis->second).c_str());
    return node;
}

std::string_view owner_name(extension_owner owner)
{
    switch(owner)
    {
        case extension_owner::robot:
            return "robot";
        case extension_owner::material:
            return "material";
        case extension_owner::link:
            return "link";
        case extension_owner::joint:
            return "joint";
        case extension_owner::visual:
            return "visual";
        case extension_owner::collision:
            return "collision";
        case extension_owner::inertial:
            return "inertial";
        case extension_owner::frame:
            return "frame";
    }
    return "robot";
}

}

pugi::xml_node host_element(pugi::xml_node robot, const extension_anchor &anchor, const axis_map &axes)
{
    const pugi::xml_node owner = owner_element(robot, anchor);
    if(!owner || leads_to_owner(owner, anchor))
        return {};
    const pugi::xml_node host = walk_path(owner, anchor.path);
    return host ? host : add_axis(owner, anchor, axes);
}

std::string describe_anchor(const extension_anchor &anchor)
{
    std::string text = std::string(owner_name(anchor.owner)) + " '" + anchor.name + "'";
    if(anchor.owner == extension_owner::visual || anchor.owner == extension_owner::collision)
        text += " " + std::to_string(anchor.index);
    return anchor.path.empty() ? text : text + " at '" + anchor.path + "'";
}

}
