#include "urdf_detail.h"

#include "meios/detail/text_location.h"
#include "meios/detail/xml_namespace.h"

#include "meios/diagnostic/diagnostic_code.h"

#include <pugixml.hpp>

#include <map>
#include <string>
#include <vector>
#include <cstddef>
#include <utility>
#include <optional>
#include <filesystem>
#include <string_view>

namespace meios::detail
{

namespace
{

struct open_element
{
    pugi::xml_node element;
    std::size_t mark;
};

pugi::xml_node element_from(pugi::xml_node node)
{
    while(node && node.type() != pugi::node_element)
        node = node.next_sibling();
    return node;
}

// The next element in document order, leaving the declarations of every subtree that ends before it.
pugi::xml_node next_element(std::vector<open_element> &open, namespace_scope &scope)
{
    pugi::xml_node next = element_from(open.back().element.first_child());
    while(!next && !open.empty())
    {
        next = element_from(open.back().element.next_sibling());
        scope.leave(open.back().mark);
        open.pop_back();
    }
    return next;
}

// A name written twice by one prefix is a duplicate_attribute, which the document-validity setting grades.
std::optional<std::string> repeated_name(pugi::xml_node element, const namespace_scope &scope)
{
    std::map<std::pair<std::string, std::string>, std::string_view> seen;
    for(pugi::xml_attribute attr : element.attributes())
    {
        const std::string_view qname = attr.name();
        expanded_name name;
        if(qname.find(':') == std::string_view::npos || is_declaration(qname) || scope.attribute_name(qname, name) != name_fault::none)
            continue;
        const auto [first, added] = seen.try_emplace({name.ns, name.local}, qname);
        if(!added && first->second != qname)
            return "attributes '" + std::string(first->second) + "' and '" + std::string(qname) + "' are both '" + name.local + "' in '" + name.ns + "' on <" + element.name() + '>';
    }
    return std::nullopt;
}

}

bool check_expanded_names(pugi::xml_node document, std::string_view text, const std::filesystem::path &file, parse_context &ctx)
{
    bool ok = true;
    const line_index lines(text);
    namespace_scope scope;
    std::vector<open_element> open;
    std::vector<declaration_report> discarded;
    for(pugi::xml_node at = element_from(document.first_child()); at; at = next_element(open, scope))
    {
        open.push_back({at, scope.enter(at, false, discarded)});
        if(const std::optional<std::string> message = repeated_name(at, scope))
            report_structural(ctx, lines.locate(at.offset_debug(), file), diagnostic_code::duplicate_expanded_attribute, *message, ok);
    }
    return ok;
}

}
