#include "collector.h"

#include "meios/detail/scope_cursor.h"
#include "meios/detail/xml_namespace.h"
#include "meios/detail/foreign_capture.h"

#include "meios/diagnostic/source_location.h"

#include <pugixml.hpp>

#include <vector>
#include <cstddef>
#include <utility>
#include <optional>

namespace meios::detail
{

namespace
{

struct depth_probe : pugi::xml_tree_walker
{
    // The children of the root have the depth 0 here and the level 2 in the capture.
    bool for_each(pugi::xml_node &node) override
    {
        return node.type() != pugi::node_element || static_cast<std::size_t>(depth()) + 2 <= max_capture_depth;
    }
};

extension element_extension(extension_node &&tree, const extension_anchor &anchor)
{
    return {extension_kind::element, std::move(tree.ns), std::move(tree.local), std::move(tree.attributes), std::move(tree.children), std::move(tree.text), std::move(tree.loc), anchor};
}

extension attribute_extension(const sdf_found &one, const namespace_scope &scope, const source_location &loc)
{
    expanded_name name;
    scope.attribute_name(one.attribute.name(), name);
    return {extension_kind::attribute, std::move(name.ns), std::move(name.local), {}, {}, one.attribute.value(), loc, one.anchor};
}

}

std::vector<extension> collect_sdf(const std::vector<sdf_found> &found, const sdf_input &in)
{
    const capture_input input{in.text, in.lines, in.ctx.document, in.ctx.log};
    scope_cursor scopes;
    std::vector<extension> out;
    pugi::xml_node carrier;
    std::vector<source_location> places;
    for(const sdf_found &one : found)
    {
        if(!one.attribute)
        {
            if(std::optional<extension_node> tree = capture_tree(one.element, scopes.at(one.element.parent()), input))
                out.push_back(element_extension(std::move(*tree), one.anchor));
            continue;
        }
        if(one.element != carrier)
            places = attribute_locations(input, one.element);
        carrier = one.element;
        out.push_back(attribute_extension(one, scopes.at(carrier), places[one.position]));
    }
    return out;
}

bool sdf_surely_arrives(pugi::xml_node tree)
{
    depth_probe probe;
    return tree.traverse(probe);
}

}
