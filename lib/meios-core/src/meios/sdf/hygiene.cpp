#include "sdf_detail.h"

#include "meios/urdf/urdf_detail.h"

#include "meios/xacro/xml_name.h"

#include "meios/diagnostic/diagnostic_code.h"

#include <pugixml.hpp>

#include <set>
#include <string>
#include <vector>
#include <string_view>

namespace meios::detail
{

namespace
{

bool holds_text(pugi::xml_node node)
{
    return (node.type() == pugi::node_pcdata || node.type() == pugi::node_cdata) && !trim_xml_space(node.value()).empty();
}

// The first comment with text on both sides, or an empty node; blank text is not a piece of a value.
pugi::xml_node interrupting_comment(pugi::xml_node element)
{
    bool begun = false;
    pugi::xml_node comment;
    for(pugi::xml_node child : element.children())
    {
        if(begun && !comment && child.type() == pugi::node_comment)
            comment = child;
        if(!holds_text(child))
            continue;
        if(comment)
            return comment;
        begun = true;
    }
    return {};
}

void check_element(pugi::xml_node element, const sdf_input &in, bool &ok)
{
    std::set<std::string_view> seen;
    for(pugi::xml_attribute attr : element.attributes())
        if(!seen.insert(attr.name()).second)
            report(in.ctx, in.at(element), diagnostic_code::duplicate_attribute, "duplicate attribute '" + std::string(attr.name()) + "' on <" + element.name() + '>', ok);
    if(const pugi::xml_node comment = interrupting_comment(element))
        report(in.ctx, in.at(comment), diagnostic_code::comment_interrupting, "a comment interrupts the text of <" + std::string(element.name()) + '>', ok);
}

void open_children(pugi::xml_node parent, std::vector<pugi::xml_node> &open)
{
    for(pugi::xml_node child = parent.last_child(); child; child = child.previous_sibling())
        if(child.type() == pugi::node_element)
            open.push_back(child);
}

}

bool check_sdf_hygiene(pugi::xml_node document, const sdf_input &in)
{
    bool ok = true;
    check_multiple_roots(document, in.lines, in.ctx.document, in.ctx, ok);
    check_trailing_garbage(in.text, in.lines, in.ctx.document, in.ctx, ok);
    std::vector<pugi::xml_node> open;
    open_children(document, open);
    while(!open.empty())
    {
        const pugi::xml_node element = open.back();
        open.pop_back();
        check_element(element, in, ok);
        open_children(element, open);
    }
    return ok;
}

}
