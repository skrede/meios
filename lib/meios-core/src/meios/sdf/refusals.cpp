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

// Without a parent the name is refused below every element.
struct refused_name
{
    std::string_view parent;
    std::string_view name;
    bool admits_false;
    std::string_view reason;
};

constexpr refused_name refused_names[] = {
        {"", "include", false, "it stands for a model in another file, which this reader does not open"},
        {"sdf", "world", false, "a world is not one robot"},
        {"sdf", "actor", false, "an animated actor is not a robot"},
        {"model", "model", false, "a model inside a model is not read, and without it the robot would lose a part"},
        {"model", "model_state", false, "it sets the model to another state than the one it is declared in"},
        {"model", "gripper", false, "the bodies a gripper takes hold of are not modeled"},
        {"model", "joint", false, "joints are not read, and without them the links would come apart"},
        {"model", "frame", false, "frames are not read, and a pose may be measured in one"},
        {"model", "static", true, "it is not false, and a model fixed to the world is not modeled"},
        {"link", "kinematic", true, "it is not false, and a link that no force moves is not modeled"},
};

const refused_name *find_refused(std::string_view parent, std::string_view name)
{
    const auto found = std::ranges::find_if(refused_names, [&](const refused_name &one) { return one.name == name && (one.parent.empty() || one.parent == parent); });
    return found == std::ranges::end(refused_names) ? nullptr : found;
}

}

bool sdf_reads_as_false(std::string_view text)
{
    return writes_sdf_default(sdf_kind::truth, "false", text);
}

bool sdf_refuses(std::string_view parent, pugi::xml_node child)
{
    const refused_name *found = find_refused(parent, child.name());
    return found != nullptr && !(found->admits_false && !splits_sdf_text(child) && sdf_reads_as_false(element_text(child)));
}

void refuse_sdf_element(pugi::xml_node element, const sdf_input &in, bool &ok)
{
    const std::string reason(find_refused(element.parent().name(), element.name())->reason);
    report_structural(in.ctx, in.at(element), diagnostic_code::unsupported_construct, sdf_placed(element) + " is refused: " + reason, ok);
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
        refuse_sdf_attribute(element, element.attribute("placement_frame"), diagnostic_code::unsupported_construct, "it places the model by one of its frames, which are not read", in,
                             ok);
}

}
