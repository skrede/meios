#ifndef HPP_GUARD_MEIOS_UNIT_XML_NAMESPACE_PROBE_H
#define HPP_GUARD_MEIOS_UNIT_XML_NAMESPACE_PROBE_H

#include "meios/detail/xml_namespace.h"
#include "meios/detail/text_location.h"
#include "meios/detail/foreign_capture.h"

#include "meios/diagnostic/level.h"
#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/diagnostic_code.h"

#include <catch2/catch_test_macros.hpp>

#include <pugixml.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <utility>
#include <optional>
#include <algorithm>
#include <filesystem>
#include <string_view>

namespace probe
{

struct note
{
    meios::level lvl;
    meios::diagnostic_code code;
    meios::source_location loc;
    std::string message;
};

struct recording_log final : meios::log_sink
{
    using meios::log_sink::log;

    void log(meios::level lvl, meios::diagnostic_code code, const meios::source_location &loc, const std::string &message) override
    {
        notes.push_back({lvl, code, loc, message});
    }

    std::vector<note> notes;
};

struct captured
{
    std::optional<meios::extension_node> node;
    std::vector<note> notes;
};

inline captured capture(const std::string &text, std::string_view root_name)
{
    pugi::xml_document doc;
    REQUIRE(doc.load_buffer(text.data(), text.size(), pugi::parse_default | pugi::parse_comments | pugi::parse_ws_pcdata));
    const pugi::xml_node root = doc.find_node([root_name](pugi::xml_node node) { return std::string_view(node.name()) == root_name; });
    REQUIRE(root);
    const meios::detail::line_index lines(text);
    const std::filesystem::path file("capture.urdf");
    recording_log log;
    meios::detail::namespace_scope scope      = meios::detail::scope_above(root, root);
    std::optional<meios::extension_node> node = meios::detail::capture_tree(root, scope, {text, lines, file, log});
    CHECK(std::ranges::all_of(log.notes, [](const note &one) { return one.lvl == meios::level::warn && one.loc.line > 0; }));
    return captured{std::move(node), std::move(log.notes)};
}

inline std::size_t coded(const captured &result, meios::diagnostic_code code, std::string_view naming = {})
{
    return static_cast<std::size_t>(std::ranges::count_if(result.notes, [&](const note &one) { return one.code == code && one.message.find(naming) != std::string::npos; }));
}

inline std::string nested(std::size_t levels)
{
    std::string text = R"(<foo:x xmlns:foo="urn:f">)";
    for(std::size_t level = 1; level < levels; ++level)
        text += "<foo:y>";
    for(std::size_t level = 1; level < levels; ++level)
        text += "</foo:y>";
    return text + "</foo:x>";
}

}

#endif
