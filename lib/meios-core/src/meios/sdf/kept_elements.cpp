#include "walk.h"

#include "meios/urdf/urdf_detail.h"

#include "meios/records/extension.h"

#include <pugixml.hpp>

#include <string>
#include <vector>
#include <cstdint>
#include <string_view>

namespace meios::detail
{

namespace
{

extension_anchor keep_part(pugi::xml_node element, std::string_view name, const std::string &link, kept_elements &kept)
{
    if(name == "inertial")
    {
        kept.inertial = element;
        return {extension_owner::inertial, link, 0, {}};
    }
    std::vector<pugi::xml_node> &alike = name == "visual" ? kept.visuals : kept.collisions;
    alike.push_back(element);
    return {name == "visual" ? extension_owner::visual : extension_owner::collision, link, static_cast<std::uint32_t>(alike.size() - 1), {}};
}

}

extension_anchor keep_sdf_element(pugi::xml_node element, const extension_anchor &above, sdf_walked &walked)
{
    const std::string_view name = element.name();
    if(name == "model")
    {
        walked.model = element;
        return above;
    }
    if(name == "link")
    {
        walked.links.push_back({element, {}});
        return {extension_owner::link, element.attribute("name").value(), 0, {}};
    }
    if(name == "joint")
    {
        walked.joints.push_back(element);
        return {extension_owner::joint, element.attribute("name").value(), 0, {}};
    }
    if(name == "frame")
    {
        walked.frames.push_back(element);
        return {extension_owner::frame, element.attribute("name").value(), 0, {}};
    }
    if(name == "inertial" || name == "visual" || name == "collision")
        return keep_part(element, name, above.name, walked.links.back().kept);
    return {above.owner, above.name, above.index, above.path.empty() ? element.name() : above.path + '/' + element.name()};
}

}
