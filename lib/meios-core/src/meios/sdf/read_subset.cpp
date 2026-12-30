#include "classify.h"

#include <span>
#include <algorithm>
#include <string_view>

namespace meios::detail
{

namespace
{

struct read_names
{
    std::string_view element;
    std::span<const std::string_view> names;
};

constexpr std::string_view sdf_children[]       = {"model"};
constexpr std::string_view model_children[]     = {"link", "joint", "frame", "pose"};
constexpr std::string_view link_children[]      = {"inertial", "visual", "collision", "pose"};
constexpr std::string_view joint_children[]     = {"parent", "child", "axis", "pose", "physics"};
constexpr std::string_view frame_children[]     = {"pose"};
constexpr std::string_view axis_children[]      = {"xyz", "limit", "dynamics", "mimic"};
constexpr std::string_view physics_children[]   = {"simbody"};
constexpr std::string_view simbody_children[]   = {"must_be_loop_joint"};
constexpr std::string_view limit_children[]     = {"lower", "upper", "effort", "velocity"};
constexpr std::string_view dynamics_children[]  = {"damping", "friction", "spring_stiffness", "spring_reference"};
constexpr std::string_view mimic_children[]     = {"multiplier", "offset", "reference"};
constexpr std::string_view inertial_children[]  = {"mass", "inertia", "pose"};
constexpr std::string_view inertia_children[]   = {"ixx", "ixy", "ixz", "iyy", "iyz", "izz"};
constexpr std::string_view visual_children[]    = {"geometry", "material", "pose"};
constexpr std::string_view collision_children[] = {"geometry", "surface", "pose"};
constexpr std::string_view geometry_children[]  = {"box", "sphere", "cylinder", "mesh"};
constexpr std::string_view box_children[]       = {"size"};
constexpr std::string_view sphere_children[]    = {"radius"};
constexpr std::string_view cylinder_children[]  = {"radius", "length"};
constexpr std::string_view mesh_children[]      = {"uri", "scale"};
constexpr std::string_view surface_children[]   = {"friction"};
constexpr std::string_view friction_children[]  = {"ode", "bullet"};
constexpr std::string_view ode_children[]       = {"mu", "mu2", "fdir1", "slip1", "slip2"};
constexpr std::string_view bullet_children[]    = {"friction", "friction2", "fdir1", "rolling_friction"};
constexpr std::string_view material_children[]  = {"diffuse"};

constexpr read_names children_read[] = {
        {"sdf", sdf_children},           {"model", model_children},       {"link", link_children},         {"joint", joint_children},         {"frame", frame_children},
        {"inertial", inertial_children}, {"inertia", inertia_children},   {"visual", visual_children},     {"collision", collision_children}, {"geometry", geometry_children},
        {"box", box_children},           {"sphere", sphere_children},     {"cylinder", cylinder_children}, {"mesh", mesh_children},           {"surface", surface_children},
        {"friction", friction_children}, {"ode", ode_children},           {"bullet", bullet_children},     {"material", material_children},   {"axis", axis_children},
        {"limit", limit_children},       {"dynamics", dynamics_children}, {"mimic", mimic_children},       {"physics", physics_children},     {"simbody", simbody_children},
};

constexpr std::string_view sdf_attributes_read[]      = {"version"};
constexpr std::string_view model_attributes_read[]    = {"name", "canonical_link", "placement_frame"};
constexpr std::string_view name_attribute_read[]      = {"name"};
constexpr std::string_view joint_attributes_read[]    = {"name", "type"};
constexpr std::string_view frame_attributes_read[]    = {"name", "attached_to"};
constexpr std::string_view xyz_attributes_read[]      = {"expressed_in"};
constexpr std::string_view mimic_attributes_read[]    = {"joint", "axis"};
constexpr std::string_view inertial_attributes_read[] = {"auto"};
constexpr std::string_view pose_attributes_read[]     = {"relative_to", "rotation_format", "degrees"};

constexpr read_names attributes_read[] = {
        {"sdf", sdf_attributes_read},     {"model", model_attributes_read}, {"link", name_attribute_read},      {"joint", joint_attributes_read},
        {"frame", frame_attributes_read}, {"visual", name_attribute_read},  {"collision", name_attribute_read}, {"inertial", inertial_attributes_read},
        {"pose", pose_attributes_read},   {"xyz", xyz_attributes_read},     {"mimic", mimic_attributes_read},
};

bool holds(std::span<const read_names> table, std::string_view element, std::string_view name)
{
    const auto row = std::ranges::find(table, element, &read_names::element);
    return row != table.end() && std::ranges::find(row->names, name) != row->names.end();
}

}

bool sdf_reads(std::string_view parent, std::string_view child)
{
    return holds(children_read, parent, child);
}

bool sdf_reads_attribute(std::string_view element, std::string_view attribute)
{
    return holds(attributes_read, element, attribute);
}

}
