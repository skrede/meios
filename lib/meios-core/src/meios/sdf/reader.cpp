#include "read_text.h"
#include "sdf_detail.h"
#include "reading_context.h"

#include "meios/sdf/sdf_reader.h"

#include "meios/urdf/urdf_detail.h"
#include "meios/urdf/showing_record_sink.h"

#include "meios/io/unpacked_display.h"

#include "meios/sink/detail/undelivered.h"

#include "meios/detail/asset_origins.h"
#include "meios/detail/document_text.h"
#include "meios/detail/text_location.h"
#include "meios/detail/forbidden_reference.h"

#include "meios/diagnostic/level.h"
#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/strictness.h"
#include "meios/diagnostic/diagnostic_code.h"

#include <pugixml.hpp>

#include <string>
#include <cstddef>
#include <optional>
#include <functional>
#include <string_view>

namespace meios
{

namespace
{

struct instruction_name_eraser final : public pugi::xml_tree_walker
{
    bool for_each(pugi::xml_node &node) override
    {
        if(node.type() != pugi::node_element)
            node.set_name("");
        return true;
    }
};

// Unless asked to keep them, pugixml drops a processing instruction or a misplaced declaration that splits a value. A
// kept one is named after its target, and pugixml finds a child by name whatever its type, so each loses its name here.
pugi::xml_parse_result load(pugi::xml_document &doc, std::string_view text)
{
    const unsigned flags                = pugi::parse_default | pugi::parse_comments | pugi::parse_ws_pcdata | pugi::parse_pi | pugi::parse_declaration;
    const pugi::xml_parse_result parsed = doc.load_buffer(text.data(), text.size(), flags);
    instruction_name_eraser eraser;
    doc.traverse(eraser);
    return parsed;
}

bool refuse_document(const detail::sdf_input &in, std::ptrdiff_t offset, const std::string &reason)
{
    in.ctx.log.log(level::error, diagnostic_code::xml_parse_error, in.lines.locate(offset, in.ctx.document), "sdf parse error: " + reason);
    return false;
}

// Ungraded by the document-validity setting: a reference XML 1.0 forbids makes the document malformed, as a parse
// failure does.
bool document_admitted(const pugi::xml_parse_result &parsed, const detail::sdf_input &in)
{
    if(!parsed)
        return refuse_document(in, parsed.offset, detail::parse_failure(in.text, parsed.description()));
    if(const std::optional<detail::forbidden_reference> hit = detail::find_forbidden_reference(in.text))
        return refuse_document(in, hit->offset, detail::forbidden_reference_message(*hit));
    return true;
}

void deliver(const detail::sdf_records &read, log_sink &log, erased_sink &sink)
{
    if(!sink.accepts_loops() && detail::refuse_loops(log, read.joints, read.loops))
        return;
    sink.on_robot(read.robot);
    for(const link<double> &node : read.links)
        sink.on_link(node);
    for(const joint<double> &edge : read.joints)
        sink.on_joint(edge);
    for(const frame<double> &item : read.frames)
        sink.on_frame(item);
    for(const extension &item : read.extensions)
        sink.on_extension(item);
    for(const floating_root<double> &item : read.floating_roots)
        sink.on_floating_root(item);
    for(const loop_constraint<double> &item : read.loops)
        sink.on_loop(item);
    sink.finish();
}

void read_document(const detail::sdf_input &in, erased_sink &sink)
{
    pugi::xml_document doc;
    if(!document_admitted(load(doc, in.text), in) || !detail::check_sdf_hygiene(doc, in))
        return;
    // The shared readers of values grade by this setting, and a value that cannot be read refuses whatever the caller chose.
    in.ctx.strict = strictness::fail;
    if(!detail::check_expanded_names(doc, in.lines, in.ctx.document, in.ctx) || !detail::admit_sdf_root(doc, in))
        return;
    if(const std::optional<detail::sdf_records> read = detail::read_sdf_model(doc.document_element(), in))
        deliver(*read, in.ctx.log, sink);
}

}

namespace detail
{

void read_sdf_text(std::string_view source, sdf_context &context, std::optional<std::reference_wrapper<asset_origins>> origins, erased_sink &sink)
{
    const std::optional<std::string> converted = converted_document(source);
    if(converted)
        source = *converted;
    reading_context reading(context, origins);
    const line_index lines(source);
    const sdf_input in{source, lines, reading.context(), context.plugins};
    if(shown_names(context.sources).empty())
        return read_document(in, sink);
    showing_record_sink records(context.sources, sink);
    read_document(in, records);
}

}

void basic_parser<sdf_reader>::parse_erased(std::string_view source, erased_sink &sink)
{
    detail::read_sdf_text(source, m_context, std::nullopt, sink);
}

}
