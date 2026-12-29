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

extension_anchor keep_named(pugi::xml_node element, std::string_view name, sdf_walked &walked)
{
    const std::string own = element.attribute("name").value();
    if(name == "link")
    {
        walked.links.push_back({element, {}});
        return {extension_owner::link, own, 0, {}};
    }
    const bool is_joint = name == "joint";
    (is_joint ? walked.joints : walked.frames).push_back(element);
    return {is_joint ? extension_owner::joint : extension_owner::frame, own, 0, {}};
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
    if(name == "link" || name == "joint" || name == "frame")
        return keep_named(element, name, walked);
    if(name == "inertial" || name == "visual" || name == "collision")
        return keep_part(element, name, above.name, walked.links.back().kept);
    return {above.owner, above.name, above.index, above.path.empty() ? element.name() : above.path + '/' + element.name()};
}

}
