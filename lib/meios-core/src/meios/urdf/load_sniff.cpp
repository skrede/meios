#include "load_sniff.h"

#include "meios/detail/text_location.h"

#include "meios/diagnostic/diagnostic_code.h"

#include <pugixml.hpp>

#include <string>
#include <optional>
#include <algorithm>
#include <filesystem>
#include <string_view>

namespace meios::detail
{

namespace
{

pugi::xml_node first_element(const pugi::xml_node &document)
{
    for(pugi::xml_node child : document.children())
        if(child.type() == pugi::node_element)
            return child;
    return {};
}

bool declares_xacro(pugi::xml_node root)
{
    return std::ranges::any_of(root.attributes(), [](pugi::xml_attribute attr) { return std::string_view(attr.name()) == "xmlns:xacro"; });
}

std::string refused_root(std::string_view name)
{
    const std::string found = "expected a <robot> root element, found <" + std::string(name) + ">";
    return name == "sdf" ? found + "; load_sdf reads an SDF document" : found;
}

}

sniff_result sniff_robot(std::string_view bytes, const std::filesystem::path &path)
{
    pugi::xml_document probe;
    const unsigned flags                = pugi::parse_default | pugi::parse_comments | pugi::parse_ws_pcdata;
    const pugi::xml_parse_result parsed = probe.load_buffer(bytes.data(), bytes.size(), flags);
    if(!parsed)
        return {load_error{offset_location(bytes, parsed.offset, path), std::string("urdf parse error: ") + parsed.description(), diagnostic_code::xml_parse_error}, false};
    const pugi::xml_node root = first_element(probe);
    if(std::string_view(root.name()) != "robot")
        return {load_error{node_location(root, bytes, path), refused_root(root.name()), diagnostic_code::non_robot_root}, false};
    return {std::nullopt, declares_xacro(root)};
}

}
