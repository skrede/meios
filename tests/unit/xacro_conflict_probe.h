#ifndef HPP_GUARD_MEIOS_UNIT_XACRO_CONFLICT_PROBE_H
#define HPP_GUARD_MEIOS_UNIT_XACRO_CONFLICT_PROBE_H

#include "xacro_include_tree.h"

#include <meios/xacro.h>

#include <meios/io/source_stack.h>
#include <meios/io/directory_source.h>

#include <meios/diagnostic/log_sink.h>

#include <pugixml.hpp>

#include <string>
#include <vector>
#include <utility>
#include <filesystem>
#include <string_view>

namespace conflict_probe
{

using files = std::vector<std::pair<std::string, std::string>>;

inline std::string binding(std::string_view uri, std::string_view body)
{
    return R"(<robot name="probe" xmlns:a=")" + std::string(uri) + R"(" xmlns:xacro="http://www.ros.org/wiki/xacro">)" + std::string(body) + "</robot>";
}

inline include_tree::expansion_result expand(const std::string &top, const files &included)
{
    const include_tree::tree held;
    for(const auto &[name, text] : included)
        held.write(name, text);
    const std::filesystem::path document = held.write("top.xacro", top);
    meios::log_sink silent;
    meios::source_stack sources{meios::directory_source{held.root(), silent}};
    return include_tree::expand_file(document, sources, silent);
}

// The URI the prefix `a` has at the one element <a:x> of the output.
inline std::string uri_of_x(const std::string &top, const files &included = {})
{
    const include_tree::expansion_result out = expand(top, included);
    pugi::xml_document read;
    if(!out || !read.load_string(out->document.c_str()))
        return "REFUSED";
    const pugi::xpath_node_set found = read.select_nodes("//*[name()='a:x']");
    if(found.size() != 1)
        return std::to_string(found.size()) + " elements";
    for(pugi::xml_node at = found[0].node(); at; at = at.parent())
        if(const pugi::xml_attribute declared = at.attribute("xmlns:a"))
            return declared.value();
    return "UNBOUND";
}

}

#endif
