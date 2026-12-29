#include "walk.h"
#include "classify.h"

#include "meios/urdf/urdf_detail.h"

#include "meios/xacro/xml_name.h"

#include "meios/detail/foreign_capture.h"

#include "meios/diagnostic/diagnostic_code.h"
#include "meios/diagnostic/source_location.h"

#include <pugixml.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <iterator>
#include <algorithm>
#include <string_view>

namespace meios::detail
{

namespace
{

// What a refused element may still say.
enum class admitted
{
    nothing,
    a_false_value,
    a_type_that_is_read
};

// Without a parent the name is refused below every element.
struct refused_name
{
    std::string_view parent;
    std::string_view name;
    admitted admits;
    std::string_view reason;
};

constexpr std::string_view not_read_in_a_joint = "it is not read in a joint yet";

constexpr refused_name refused_names[] = {
        {"", "include", admitted::nothing, "it stands for a model in another file, which this reader does not open"},
        {"sdf", "world", admitted::nothing, "a world is not one robot"},
        {"sdf", "actor", admitted::nothing, "an animated actor is not a robot"},
        {"model", "model", admitted::nothing, "a model inside a model is not read, and without it the robot would lose a part"},
        {"model", "model_state", admitted::nothing, "it sets the model to another state than the one it is declared in"},
        {"model", "gripper", admitted::nothing, "the bodies a gripper takes hold of are not modeled"},
        {"model", "joint", admitted::a_type_that_is_read, "which are not read, and without it the links would come apart"},
        {"model", "static", admitted::a_false_value, "it is not false, and a model fixed to the world is not modeled"},
        {"link", "kinematic", admitted::a_false_value, "it is not false, and a link that no force moves is not modeled"},
        {"joint", "gearbox_ratio", admitted::nothing, not_read_in_a_joint},
        {"joint", "gearbox_reference_body", admitted::nothing, not_read_in_a_joint},
        {"joint", "thread_pitch", admitted::nothing, not_read_in_a_joint},
        {"joint", "screw_thread_pitch", admitted::nothing, not_read_in_a_joint},
        {"joint", "axis", admitted::nothing, not_read_in_a_joint},
        {"joint", "axis2", admitted::nothing, not_read_in_a_joint},
        {"joint", "physics", admitted::nothing, not_read_in_a_joint},
        {"joint", "sensor", admitted::nothing, not_read_in_a_joint},
};

// Those that joint.sdf lists, but the one that is read. Any other word is no type, which the reader of the joint reports.
constexpr std::string_view refused_joint_types[] = {"continuous", "revolute", "gearbox", "revolute2", "prismatic", "ball", "screw", "universal"};

std::string_view joint_type(pugi::xml_node joint)
{
    return trim_xml_space(joint.attribute("type").value());
}

const refused_name *find_refused(std::string_view parent, std::string_view name)
{
    const auto found = std::ranges::find_if(refused_names, [&](const refused_name &one) { return one.name == name && (one.parent.empty() || one.parent == parent); });
    return found == std::ranges::end(refused_names) ? nullptr : found;
}

bool admits(const refused_name &row, pugi::xml_node element)
{
    if(row.admits == admitted::a_type_that_is_read)
        return std::ranges::find(refused_joint_types, joint_type(element)) == std::ranges::end(refused_joint_types);
    return row.admits == admitted::a_false_value && !splits_sdf_text(element) && sdf_reads_as_false(element_text(element));
}

}

bool sdf_reads_as_false(std::string_view text)
{
    return writes_sdf_default(sdf_kind::truth, "false", text);
}

bool sdf_refuses(std::string_view parent, pugi::xml_node child)
{
    const refused_name *found = find_refused(parent, child.name());
    return found != nullptr && !admits(*found, child);
}

void refuse_sdf_element(pugi::xml_node element, const sdf_input &in, bool &ok)
{
    const refused_name &row = *find_refused(element.parent().name(), element.name());
    const std::string typed = row.admits == admitted::a_type_that_is_read ? "it is one of the '" + std::string(joint_type(element)) + "' joints, " : std::string();
    report_structural(in.ctx, in.at(element), diagnostic_code::unsupported_construct, sdf_placed(element) + " is refused: " + typed + std::string(row.reason), ok);
}

void refuse_sdf_repeat(pugi::xml_node element, const sdf_input &in, bool &ok)
{
    report_structural(in.ctx, in.at(element), diagnostic_code::unsupported_construct, sdf_placed(element) + " is written twice, where the specification allows it once", ok);
}

void refuse_sdf_attribute(pugi::xml_node element, pugi::xml_attribute attr, diagnostic_code code, std::string_view reason, const sdf_input &in, bool &ok)
{
    const std::vector<source_location> places = attribute_locations({in.text, in.lines, in.ctx.document, in.ctx.log}, element);
    const auto position                       = std::distance(element.attributes_begin(), pugi::xml_attribute_iterator(attr, element));
    report_structural(in.ctx, places[static_cast<std::size_t>(position)], code,
                      "attribute '" + std::string(attr.name()) + "' on " + sdf_named(element) + " is refused: " + std::string(reason), ok);
}

void check_sdf_refused_attributes(pugi::xml_node element, const sdf_input &in, bool &ok)
{
    const std::string_view name = element.name();
    if(name == "inertial")
    {
        const pugi::xml_attribute automatic = element.attribute("auto");
        const std::string_view value        = automatic.value();
        if(automatic && (trim_xml_space(value).empty() || !sdf_reads_as_false(value)))
            refuse_sdf_attribute(element, automatic, diagnostic_code::unsupported_construct, "it is not false, and an inertia computed from the shapes is not supported", in, ok);
    }
    if(name == "model" && !trim_xml_space(element.attribute("placement_frame").value()).empty())
        refuse_sdf_attribute(element, element.attribute("placement_frame"), diagnostic_code::unsupported_construct,
                             "it places the model by one of its frames, and this reader places a model by its own frame only", in, ok);
}

}
