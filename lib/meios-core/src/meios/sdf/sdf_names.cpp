#include "walk.h"
#include "sdf_names.h"

#include "meios/urdf/urdf_detail.h"

#include "meios/xacro/xml_name.h"

#include "meios/diagnostic/diagnostic_code.h"

#include <pugixml.hpp>

#include <span>
#include <string>
#include <algorithm>
#include <string_view>

namespace meios::detail
{

namespace
{

constexpr std::string_view named_in_part[]  = {"visual", "collision", "sensor"};
constexpr std::string_view named_in_model[] = {"link", "joint", "frame"};

bool holds(std::span<const std::string_view> kinds, std::string_view kind)
{
    return std::ranges::find(kinds, kind) != kinds.end();
}

bool blank(pugi::xml_attribute attr)
{
    return trim_xml_space(attr.value()).empty();
}

// The names isReservedName and recursiveSiblingNoDoubleColonInNames of libsdformat refuse, which trims a name first.
// Empty for any other.
std::string_view reserved_fault(std::string_view written)
{
    const std::string_view name = trim_xml_space(written);
    if(name.find("::") != std::string_view::npos)
        return "holds '::', which the format keeps for the names of nested models";
    if(name == "world" || (name.size() >= 4 && name.starts_with("__") && name.ends_with("__")))
        return "is reserved by the format";
    return {};
}

}

bool sdf_names::admit(pugi::xml_node element, const sdf_input &in)
{
    const std::string_view kind = element.name();
    bool ok                     = true;
    if(kind == "link" || kind == "joint")
        for(const std::string_view part : named_in_part)
            m_taken.erase(part);
    if(kind == "model" || holds(named_in_model, kind) || holds(named_in_part, kind))
        take(element, in, ok);
    if(kind == "sensor" && blank(element.attribute("type")))
        report_structural(in.ctx, in.at(element), diagnostic_code::missing_required_field, sdf_named(element) + " declares no type", ok);
    return ok;
}

// Compared as the bytes written, since folding case or space would invent an equality the document never stated.
void sdf_names::take(pugi::xml_node element, const sdf_input &in, bool &ok)
{
    const std::string kind         = element.name();
    const pugi::xml_attribute name = element.attribute("name");
    if(blank(name))
        return report_structural(in.ctx, in.at(element), diagnostic_code::empty_name, '<' + kind + "> carries no name", ok);
    if(const std::string_view fault = reserved_fault(name.value()); !fault.empty())
        report_structural(in.ctx, in.at(element), diagnostic_code::reserved_frame_name, kind + " name '" + name.value() + "' " + std::string(fault), ok);
    const std::string_view set  = holds(named_in_model, kind) ? "link" : element.name();
    const auto [holder, is_new] = m_taken[set].emplace(name.value(), element.name());
    if(is_new)
        return;
    const std::string fault = holder->second == kind ? "is declared twice" : "is already that of a <" + std::string(holder->second) + '>';
    report_structural(in.ctx, in.at(element), diagnostic_code::duplicate_name, kind + " name '" + name.value() + "' " + fault, ok);
}

}
