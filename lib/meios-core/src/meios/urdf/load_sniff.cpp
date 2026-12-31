#include "load_sniff.h"

#include "meios/load/root_element.h"

#include "meios/detail/document_text.h"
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
        return {load_error{offset_location(bytes, parsed.offset, path), "urdf parse error: " + parse_failure(bytes, parsed.description()), diagnostic_code::xml_parse_error}, false};
    const pugi::xml_node root = first_element(probe);
    if(std::string_view(root.name()) != "robot")
        return {load_error{node_location(root, line_index(bytes), path), refused_root(root.name()), diagnostic_code::non_robot_root}, false};
    return {std::nullopt, declares_xacro(root)};
}

}
