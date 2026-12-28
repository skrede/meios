#include "walk.h"
#include "classify.h"
#include "collector.h"

#include "meios/urdf/urdf_detail.h"

#include "meios/diagnostic/level.h"
#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/diagnostic_code.h"

#include <pugixml.hpp>

#include <string>
#include <string_view>

namespace meios::detail
{

namespace
{

struct written_shapes
{
    pugi::xml_node first;
    pugi::xml_node other;
};

// One shape written twice is a repeat, which the walk refuses when it gets there.
written_shapes shapes_in(pugi::xml_node node, const sdf_element &row)
{
    written_shapes found;
    for(pugi::xml_node child : node.children())
    {
        if(find_sdf_child(row, child.name()) == nullptr)
            continue;
        if(!found.first)
            found.first = child;
        else if(!found.other && std::string_view(child.name()) != found.first.name())
            found.other = child;
    }
    return found;
}

// The part no record can hold, or nothing.
pugi::xml_node unmodeled_part(pugi::xml_node shape)
{
    if(!sdf_reads(shape.parent().name(), shape.name()))
        return shape;
    return std::string_view(shape.name()) == "mesh" ? shape.child("submesh") : pugi::xml_node();
}

sdf_shape refuse_shape(pugi::xml_node at, diagnostic_code code, const std::string &message, const sdf_input &in)
{
    bool unused = true;
    report_structural(in.ctx, in.at(at), code, message, unused);
    return sdf_shape::refuse;
}

}

sdf_shape judge_sdf_shape(pugi::xml_node owner, const sdf_element &row, const sdf_input &in)
{
    const sdf_child *place = find_sdf_child(row, "geometry");
    if(place == nullptr)
        return sdf_shape::keep;
    const pugi::xml_node node = owner.child("geometry");
    if(!node)
        return refuse_shape(owner, diagnostic_code::missing_geometry, sdf_placed(owner) + " declares no <geometry>", in);
    const written_shapes found = shapes_in(node, sdf_element_of(*place));
    if(!found.first)
        return refuse_shape(node, diagnostic_code::missing_geometry, "the <geometry> of " + sdf_placed(owner) + " declares no shape", in);
    if(found.other)
        return refuse_shape(found.other, diagnostic_code::unsupported_construct,
                            "the <geometry> of " + sdf_placed(owner) + " declares two shapes, <" + found.first.name() + "> and <" + found.other.name() + '>', in);
    const pugi::xml_node part = unmodeled_part(found.first);
    if(!part)
        return sdf_shape::keep;
    in.ctx.log.log(level::warn, diagnostic_code::unsupported_element, in.at(owner),
                   sdf_placed(owner) + " is not read, since this reader does not model <" + part.name() + '>' + (sdf_surely_arrives(owner) ? ", and is delivered as an extension" : ""));
    return sdf_shape::leave_out;
}

}
