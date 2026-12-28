#include "sdf_detail.h"

#include "meios/urdf/urdf_detail.h"

#include "meios/records/material.h"

#include "meios/detail/foreign_capture.h"

#include <pugixml.hpp>

#include <span>
#include <cstddef>
#include <utility>
#include <optional>

namespace meios::detail
{

bool read_sdf_material(pugi::xml_node visual, std::optional<material<double>> &out, const sdf_input &in)
{
    const pugi::xml_node source = visual.child("material");
    // Three numbers are a color without an alpha, as libsdformat reads them.
    const std::size_t count   = count_tokens(element_text(source.child("diffuse"))) == 3 ? 3 : 4;
    double color[4]           = {0.0, 0.0, 0.0, 1.0};
    const sdf_outcome outcome = read_sdf_value(source, "diffuse", std::span(color).first(count), in);
    if(outcome != sdf_outcome::read)
        return outcome == sdf_outcome::absent;
    material<double> built{};
    built.color = rgba<double>{color[0], color[1], color[2], color[3]};
    out         = std::move(built);
    return true;
}

}
