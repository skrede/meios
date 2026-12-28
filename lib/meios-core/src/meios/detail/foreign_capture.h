#ifndef HPP_GUARD_MEIOS_DETAIL_FOREIGN_CAPTURE_H
#define HPP_GUARD_MEIOS_DETAIL_FOREIGN_CAPTURE_H

#include "text_location.h"
#include "xml_namespace.h"

#include "meios/records/extension.h"

#include "meios/diagnostic/log_sink.h"

#include <pugixml.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <optional>
#include <filesystem>
#include <string_view>

namespace meios::detail
{

inline constexpr std::size_t max_capture_depth = 128;

struct capture_input
{
    std::string_view text;
    const line_index &lines;
    const std::filesystem::path &file;
    log_sink &log;
};

// All text and CDATA directly inside the element, joined over whatever stands between, with XML space trimmed at both ends.
std::string element_text(pugi::xml_node element);

// Where the value of each of the host's attributes starts, or the host itself where the raw tag cannot place one.
std::vector<source_location> attribute_locations(const capture_input &in, pugi::xml_node host);

// Enters the element's declarations and fills out without its children. When the element is dropped the scope is left
// as found and the result is absent; otherwise the caller leaves the returned mark once the subtree is done.
std::optional<std::size_t> capture_element(pugi::xml_node element, namespace_scope &scope, const capture_input &in, extension_node &out);

// Copies the tree iteratively, so no input nests the stack. A name that cannot be keyed by URI, and xacro content, is
// dropped with a warning; a tree deeper than max_capture_depth (the root is level 1) is dropped whole. The scope holds
// the declarations above the root and is left as it was found.
std::optional<extension_node> capture_tree(pugi::xml_node root, namespace_scope &scope, const capture_input &in);

}

#endif
