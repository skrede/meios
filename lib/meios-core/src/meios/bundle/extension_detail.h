#ifndef HPP_GUARD_MEIOS_CORE_BUNDLE_EXTENSION_DETAIL_H
#define HPP_GUARD_MEIOS_CORE_BUNDLE_EXTENSION_DETAIL_H

#include "meios/records/extension.h"

#include "meios/math/vector3.h"

#include <pugixml.hpp>

#include <map>
#include <tuple>
#include <string>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <functional>

namespace meios::detail
{

// Each URI maps to the number of its generated prefix, so the declarations can be written in order of first appearance.
using prefix_map = std::map<std::string, std::size_t, std::less<>>;

using axis_map = std::map<std::string, vector3<double>, std::less<>>;

using attribute_key = std::tuple<extension_owner, std::string, std::uint32_t, std::string, std::string, std::string>;

void assign_prefixes(const extension &item, prefix_map &prefixes);

void declare_prefixes(pugi::xml_node robot, const prefix_map &prefixes);

void append_extension(pugi::xml_node host, const extension &item, const prefix_map &prefixes);

pugi::xml_node find_host(pugi::xml_node robot, const extension_anchor &anchor);

pugi::xml_node add_axis(pugi::xml_node robot, const extension_anchor &anchor, const axis_map &axes);

std::string describe_anchor(const extension_anchor &anchor);

std::string describe_extension(const extension &item);

std::optional<std::string> extension_fault(const extension &item);

attribute_key host_key(const extension &item);

}

#endif
