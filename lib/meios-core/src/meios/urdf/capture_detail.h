#ifndef HPP_GUARD_MEIOS_URDF_CAPTURE_DETAIL_H
#define HPP_GUARD_MEIOS_URDF_CAPTURE_DETAIL_H

#include "urdf_detail.h"

#include "meios/records/link.h"
#include "meios/records/extension.h"

#include "meios/detail/text_location.h"
#include "meios/detail/xml_namespace.h"
#include "meios/detail/foreign_capture.h"

#include "meios/diagnostic/log_sink.h"

#include <pugixml.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string_view>

namespace meios::detail
{

enum class child_class
{
    standard,
    block,
    foreign,
    xacro,
    unbound,
    malformed,
    unknown
};

// Holds the declarations in scope at one element and moves by entering and leaving only the levels that differ, so a
// document of many siblings does not enter their shared ancestors once for each.
class scope_cursor
{
    struct level
    {
        pugi::xml_node element;
        std::size_t mark;
    };

public:
    // The declarations of host and its ancestors, without the default ones.
    namespace_scope &at(pugi::xml_node host);

private:
    std::vector<level> m_open;
    namespace_scope m_scope;
};

bool is_extension_block(std::string_view name);

// The one decision both the vocabulary warnings and the capture follow, so an element is delivered or warned about,
// never neither.
child_class classify_child(pugi::xml_node parent, pugi::xml_node child, scope_cursor &scopes);

// The text, the file and the log are borrowed for the one parse the collector is built for.
class extension_collector
{
    struct located
    {
        std::ptrdiff_t offset;
        extension item;
    };

public:
    extension_collector(std::string_view text, const std::filesystem::path &file, log_sink &log);

    extension_collector(const extension_collector &) = delete;

    extension_collector &operator=(const extension_collector &) = delete;

    void collect(pugi::xml_node owner_element, extension_owner owner, const std::string &name, std::uint32_t index);

    // Reads the record before its inline materials are lifted, since a lifted one owns the content written inside it.
    void collect_link(pugi::xml_node node, const link<double> &built, const kept_elements &kept);

    std::vector<extension> sorted();

private:
    line_index m_lines;
    scope_cursor m_scopes;
    capture_input m_input;
    std::vector<located> m_found;

    void walk(pugi::xml_node owner_element, const extension_anchor &owner, pugi::xml_node apart);

    void deliver(pugi::xml_node element, child_class kind, extension_anchor anchor);

    void collect_visual(pugi::xml_node node, const visual<double> &built, const std::string &link_name, std::uint32_t index);
};

}

#endif
