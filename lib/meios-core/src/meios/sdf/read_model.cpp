#include "sdf_detail.h"

#include "meios/urdf/urdf_detail.h"

#include "meios/diagnostic/diagnostic_code.h"

#include <pugixml.hpp>

#include <string>
#include <vector>
#include <optional>

namespace meios::detail
{

namespace
{

std::optional<sdf_records> refuse_sdf(pugi::xml_node at, diagnostic_code code, const std::string &message, const sdf_input &in)
{
    bool unused = true;
    report_structural(in.ctx, in.at(at), code, message, unused);
    return std::nullopt;
}

link<double> read_sdf_link(pugi::xml_node node, const sdf_input &in)
{
    link<double> built{};
    built.name       = node.attribute("name").value();
    built.origin_loc = in.at(node);
    return built;
}

}

std::optional<sdf_records> read_sdf_model(pugi::xml_node root, const sdf_input &in)
{
    const pugi::xml_node model = root.child("model");
    if(!model)
        return refuse_sdf(root, diagnostic_code::missing_required_field, "<sdf> holds no <model>", in);
    sdf_records read{{model.attribute("name").value(), std::nullopt}, {}, {}};
    for(const pugi::xml_node node : model.children("link"))
        read.links.push_back(read_sdf_link(node, in));
    if(read.links.empty())
        return refuse_sdf(model, diagnostic_code::no_links, "<model> declares no links", in);
    return read;
}

}
