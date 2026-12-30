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

// The older versions libsdformat 16.1 converts; its sdf/embedSdf.py leaves out the recipe for 1.0.
constexpr std::array<std::string_view, 6> convertible_versions{"1.2", "1.3", "1.4", "1.5", "1.6", "1.7"};

std::string version_refusal(std::string_view version)
{
    const std::string range = ", and versions 1.8 to 1.12 are read; ";
    if(version.empty())
        return "<sdf> declares no version" + range + "no conversion applies, and the author of the file has to state its version";
    const std::string declared = "<sdf> declares version '" + std::string(version) + '\'' + range;
    if(std::ranges::find(convertible_versions, version) != convertible_versions.end())
        return declared + "`gz sdf -p FILE` prints it in the version of the installed libsdformat";
    return declared + "this one is not supported, and no conversion applies";
}

bool admit_version(pugi::xml_node root, const sdf_input &in)
{
    const std::string_view version = root.attribute("version").value();
    if(std::ranges::find(read_versions, version) != read_versions.end())
        return true;
    bool ok = true;
    report_structural(in.ctx, in.at(root), diagnostic_code::unsupported_version, version_refusal(version), ok);
    return ok;
}

std::string refused_root(std::string_view name)
{
    const std::string found = "the root element is <" + std::string(name) + ">, and an SDF document has <sdf>";
    return name == "robot" ? found + "; load_urdf reads a URDF document" : found;
}

}

bool admit_sdf_root(pugi::xml_node document, const sdf_input &in)
{
    const pugi::xml_node root = document.find_child([](pugi::xml_node child) { return child.type() == pugi::node_element; });
    if(root.name() == std::string_view("sdf"))
        return admit_version(root, in);
    bool ok = true;
    report_structural(in.ctx, in.at(root), diagnostic_code::unexpected_root, refused_root(root.name()), ok);
    return ok;
}

}
