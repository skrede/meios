#include "walk.h"
#include "collector.h"
#include "sdf_detail.h"

#include "meios/urdf/urdf_detail.h"

#include "meios/diagnostic/diagnostic_code.h"

#include <pugixml.hpp>

#include <string>
#include <utility>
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

}

std::optional<sdf_records> read_sdf_model(pugi::xml_node root, const sdf_input &in)
{
    const sdf_walked walked = walk_sdf(root, in);
    if(!walked.ok)
        return std::nullopt;
    if(!walked.model)
        return refuse_sdf(root, diagnostic_code::missing_required_field, "<sdf> holds no <model>", in);
    sdf_records read{{walked.model.attribute("name").value(), std::nullopt}, {}, {}};
    bool ok = check_sdf_pose(walked.model, in);
    if(walked.links.empty())
        return refuse_sdf(walked.model, diagnostic_code::no_links, "<model> declares no links", in);
    for(const sdf_link_nodes &one : walked.links)
    {
        std::optional<link<double>> built = read_sdf_link(one, in);
        ok                                = built.has_value() && ok;
        if(built)
            read.links.push_back(std::move(*built));
    }
    if(!ok)
        return std::nullopt;
    read.extensions = collect_sdf(walked.found, in);
    return read;
}

}
