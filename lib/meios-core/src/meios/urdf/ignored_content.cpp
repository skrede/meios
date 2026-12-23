#include "capture_detail.h"

#include "meios/detail/foreign_capture.h"

#include "meios/diagnostic/level.h"
#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/diagnostic_code.h"
#include "meios/diagnostic/source_location.h"

#include <pugixml.hpp>

#include <set>
#include <string>
#include <vector>
#include <cstddef>
#include <string_view>

namespace meios::detail
{

namespace
{

// The precedence read_geometry gives several shapes in one <geometry>.
pugi::xml_node shape_read(pugi::xml_node geometry)
{
    for(const char *shape : {"box", "cylinder", "sphere", "mesh"})
        if(const pugi::xml_node found = geometry.child(shape))
            return found;
    return {};
}

void warn_attributes(pugi::xml_node element, const std::string &reason, scope_cursor &scopes, const capture_input &in)
{
    std::vector<source_location> places;
    std::set<std::string_view> seen;
    std::size_t index = 0;
    for(pugi::xml_attribute attr : element.attributes())
    {
        const std::size_t position = index++;
        const attribute_class kind = classify_attribute(element, attr, scopes);
        if(kind != attribute_class::foreign || !seen.insert(attr.name()).second)
            continue;
        if(places.empty())
            places = attribute_locations(in, element);
        in.log.log(level::warn, diagnostic_code::ignored_extension_dropped, places[position], drop_message(element, attr, kind) + reason);
    }
}

}

child_filter::child_filter(pugi::xml_node parent)
        : m_parent(parent.name())
        , m_shape(m_parent == "geometry" ? shape_read(parent) : pugi::xml_node())
        , m_seen()
{
}

bool child_filter::ignores(pugi::xml_node child)
{
    const std::string_view name = child.name();
    if(m_parent == "robot" || name == "visual" || name == "collision")
        return false;
    return m_parent == "geometry" ? child != m_shape : !m_seen.insert(name).second;
}

void warn_ignored(pugi::xml_node ignored, scope_cursor &scopes, const capture_input &in)
{
    const std::string reason = ": the reader ignores the <" + std::string(ignored.name()) + "> that holds it, since it takes only one there";
    std::vector<pugi::xml_node> open{ignored};
    while(!open.empty())
    {
        const pugi::xml_node at = open.back();
        open.pop_back();
        const child_class kind = at == ignored ? child_class::standard : classify_child(at.parent(), at, scopes);
        if(kind == child_class::block || kind == child_class::foreign)
            in.log.log(level::warn, diagnostic_code::ignored_extension_dropped, in.lines.locate(at.offset_debug(), in.file), drop_message(at.parent(), at, kind) + reason);
        if(kind != child_class::standard)
            continue;
        warn_attributes(at, reason, scopes, in);
        for(pugi::xml_node child = at.last_child(); child; child = child.previous_sibling())
            if(child.type() == pugi::node_element)
                open.push_back(child);
    }
}

}
