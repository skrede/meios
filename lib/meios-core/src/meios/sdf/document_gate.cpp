#include "sdf_detail.h"

#include "meios/urdf/urdf_detail.h"

#include "meios/diagnostic/diagnostic_code.h"

#include <pugixml.hpp>

#include <array>
#include <string>
#include <algorithm>
#include <string_view>

namespace meios::detail
{

namespace
{

// Compared as text: read as a number, 1.10 would be 1.1.
constexpr std::array<std::string_view, 5> read_versions{"1.8", "1.9", "1.10", "1.11", "1.12"};

bool admit_version(pugi::xml_node root, const sdf_input &in)
{
    const pugi::xml_attribute declared = root.attribute("version");
    if(declared && std::ranges::find(read_versions, std::string_view(declared.value())) != read_versions.end())
        return true;
    const std::string found = declared ? "version '" + std::string(declared.value()) + '\'' : "no version";
    bool ok                 = true;
    report_structural(in.ctx, in.at(root), diagnostic_code::unsupported_version,
                      "<sdf> declares " + found + ", and versions 1.8 to 1.12 are read; `gz sdf -p FILE` prints an older file in a newer version", ok);
    return ok;
}

}

bool admit_sdf_root(pugi::xml_node document, const sdf_input &in)
{
    const pugi::xml_node root = document.find_child([](pugi::xml_node child) { return child.type() == pugi::node_element; });
    if(root.name() == std::string_view("sdf"))
        return admit_version(root, in);
    bool ok = true;
    report_structural(in.ctx, in.at(root), diagnostic_code::unexpected_root, "the root element is <" + std::string(root.name()) + ">, and an SDF document has <sdf>", ok);
    return ok;
}

}
