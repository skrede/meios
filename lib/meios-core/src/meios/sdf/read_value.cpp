#include "sdf_detail.h"

#include "meios/urdf/urdf_detail.h"

#include "meios/xacro/xml_name.h"

#include "meios/detail/foreign_capture.h"

#include "meios/diagnostic/diagnostic_code.h"

#include <pugixml.hpp>

#include <span>
#include <string>
#include <utility>
#include <optional>

namespace meios::detail
{

namespace
{

// Two runs of plain text stand side by side only where something was between them that the tree does not hold, such as a
// processing instruction or a plugin taken out. A comment there was judged before, at the caller's setting.
bool splits_text(pugi::xml_node element)
{
    bool begun                 = false;
    bool split                 = false;
    pugi::xml_node_type before = pugi::node_null;
    for(pugi::xml_node child : element.children())
    {
        const pugi::xml_node_type type = child.type();
        split                          = split || (begun && (type == pugi::node_element || (type == pugi::node_pcdata && before == pugi::node_pcdata)));
        before                         = type;
        if((type != pugi::node_pcdata && type != pugi::node_cdata) || trim_xml_space(child.value()).empty())
            continue;
        if(split)
            return true;
        begun = true;
    }
    return false;
}

bool refuse_absent(pugi::xml_node parent, const char *name, const sdf_input &in)
{
    bool ok = true;
    report_structural(in.ctx, in.at(parent), diagnostic_code::missing_required_field, '<' + std::string(parent.name()) + "> declares no <" + name + '>', ok);
    return ok;
}

}

bool check_sdf_text_whole(pugi::xml_node element, diagnostic_code code, const sdf_input &in)
{
    bool ok = true;
    if(splits_text(element))
        report_structural(in.ctx, in.at(element), code, "the text of <" + std::string(element.name()) + "> is in pieces, with something else between them", ok);
    return ok;
}

sdf_outcome read_sdf_value(pugi::xml_node parent, const char *name, std::span<double> out, const sdf_input &in)
{
    const pugi::xml_node child = parent.child(name);
    const std::string text     = element_text(child);
    // Asked of the reader's own tokens: it keeps the default of a text without any, which would pass for a value read.
    if(count_tokens(text) == 0)
        return sdf_outcome::absent;
    const bool ok = check_sdf_text_whole(child, diagnostic_code::invalid_number, in) && read_scalars(text, out.data(), out.size(), in.ctx, in.at(child), name);
    return ok ? sdf_outcome::read : sdf_outcome::refused;
}

bool require_sdf_value(pugi::xml_node parent, const char *name, std::span<double> out, const sdf_input &in)
{
    const sdf_outcome outcome = read_sdf_value(parent, name, out, in);
    if(outcome == sdf_outcome::absent)
        return refuse_absent(parent, name, in);
    return outcome == sdf_outcome::read;
}

std::optional<std::string> require_sdf_text(pugi::xml_node parent, const char *name, diagnostic_code split, const sdf_input &in)
{
    const pugi::xml_node child = parent.child(name);
    std::string text           = element_text(child);
    const bool ok              = text.empty() ? refuse_absent(parent, name, in) : check_sdf_text_whole(child, split, in);
    return ok ? std::optional(std::move(text)) : std::nullopt;
}

}
