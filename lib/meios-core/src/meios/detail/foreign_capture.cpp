#include "foreign_capture.h"

#include "meios/diagnostic/level.h"
#include "meios/diagnostic/diagnostic_code.h"

#include <pugixml.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <utility>
#include <optional>
#include <functional>

namespace meios::detail
{

namespace
{

struct frame
{
    std::reference_wrapper<extension_node> target;
    pugi::xml_node cursor;
    std::size_t mark;
};

struct walk
{
    namespace_scope &scope;
    const capture_input &in;
    std::vector<frame> stack;
};

pugi::xml_node next_element(frame &top)
{
    while(top.cursor && top.cursor.type() != pugi::node_element)
        top.cursor = top.cursor.next_sibling();
    const pugi::xml_node found = top.cursor;
    if(found)
        top.cursor = found.next_sibling();
    return found;
}

// False once an element lies below max_capture_depth; the stack holds one frame per open level.
bool step(walk &w)
{
    const pugi::xml_node child = next_element(w.stack.back());
    if(!child)
    {
        w.scope.leave(w.stack.back().mark);
        w.stack.pop_back();
        return true;
    }
    if(w.stack.size() >= max_capture_depth)
        return false;
    extension_node &parent = w.stack.back().target;
    extension_node node{};
    const std::optional<std::size_t> mark = capture_element(child, w.scope, w.in, node);
    if(mark)
    {
        parent.children.push_back(std::move(node));
        w.stack.push_back({parent.children.back(), child.first_child(), *mark});
    }
    return true;
}

}

std::optional<extension_node> capture_tree(pugi::xml_node root, namespace_scope &scope, const capture_input &in)
{
    walk w{scope, in, {}};
    std::optional<extension_node> captured(std::in_place);
    const std::optional<std::size_t> mark = capture_element(root, scope, in, *captured);
    if(!mark)
        return std::nullopt;
    w.stack.push_back({*captured, root.first_child(), *mark});
    bool within = true;
    while(within && !w.stack.empty())
        within = step(w);
    if(within)
        return captured;
    scope.leave(*mark);
    in.log.log(level::warn, diagnostic_code::foreign_element_dropped, in.lines.locate(root.offset_debug(), in.file),
               "dropping <" + std::string(root.name()) + ">: it nests deeper than " + std::to_string(max_capture_depth) + " levels");
    return std::nullopt;
}

}
