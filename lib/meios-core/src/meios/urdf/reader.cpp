#include "urdf_detail.h"
#include "capture_detail.h"
#include "showing_context.h"
#include "showing_record_sink.h"

#include "meios/urdf/urdf_reader.h"

#include "meios/records/extension.h"
#include "meios/records/robot_info.h"

#include "meios/model/tree.h"

#include "meios/io/unpacked_display.h"

#include "meios/detail/asset_origins.h"
#include "meios/detail/document_text.h"
#include "meios/detail/text_location.h"
#include "meios/detail/forbidden_reference.h"

#include "meios/diagnostic/level.h"
#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/diagnostic_code.h"

#include <pugixml.hpp>

#include <string>
#include <optional>
#include <filesystem>
#include <string_view>

namespace meios
{

namespace
{

pugi::xml_node robot_root(pugi::xml_node document)
{
    for(pugi::xml_node child : document.children())
        if(child.type() == pugi::node_element)
            return child;
    return {};
}

template <typename Sink>
void emit_materials(pugi::xml_node robot, const detail::line_index &lines, const std::filesystem::path &file,
                    parse_context &ctx, detail::material_table &table,
                    detail::extension_collector &collector, Sink &sink)
{
    for(pugi::xml_node node : robot.children("material"))
        if(std::optional<material<double>> mat = detail::extract_material(node, lines, file, ctx))
        {
            table.emplace(mat->name, *mat);
            sink.on_material(*mat);
            collector.collect(node, extension_owner::material, mat->name, 0);
        }
}

template <typename Sink>
void lift_inline_materials(link<double> &built, detail::material_table &table, Sink &sink)
{
    for(visual<double> &vis : built.visuals)
    {
        if(!vis.material_inline || vis.material_inline->name.empty())
            continue;
        if(table.emplace(vis.material_inline->name, *vis.material_inline).second)
            sink.on_material(*vis.material_inline);
        vis.material_ref = vis.material_inline->name;
        vis.material_inline.reset();
    }
}

template <typename Sink>
void emit_links(pugi::xml_node robot, const detail::line_index &lines, const std::filesystem::path &file,
                parse_context &ctx, detail::material_table &table,
                detail::extension_collector &collector, Sink &sink)
{
    for(pugi::xml_node node : robot.children("link"))
    {
        detail::kept_elements kept;
        link<double> built = detail::extract_link(node, lines, file, ctx, table, kept);
        collector.collect_link(node, built, kept);
        lift_inline_materials(built, table, sink);
        sink.on_link(built);
    }
}

std::optional<std::string> declared_version(pugi::xml_node robot)
{
    if(pugi::xml_attribute version = robot.attribute("version"))
        return std::string(version.value());
    return std::nullopt;
}

template <typename Sink>
void emit_joints(pugi::xml_node robot, const detail::line_index &lines, const std::filesystem::path &file,
                 parse_context &ctx, detail::extension_collector &collector, Sink &sink)
{
    for(pugi::xml_node node : robot.children("joint"))
        if(std::optional<joint<double>> built = detail::extract_joint(node, lines, file, ctx))
        {
            sink.on_joint(*built);
            collector.collect(node, extension_owner::joint, built->name, 0);
        }
}

void emit_robot(pugi::xml_node robot, const detail::line_index &lines, const std::filesystem::path &file, parse_context &ctx, erased_sink &sink)
{
    detail::material_table table;
    detail::extension_collector collector(lines, file, ctx.log);
    collector.collect(robot, extension_owner::robot, {}, 0);
    sink.on_robot(robot_info{ std::string(robot.attribute("name").value()), declared_version(robot) });
    emit_materials(robot, lines, file, ctx, table, collector, sink);
    emit_links(robot, lines, file, ctx, table, collector, sink);
    emit_joints(robot, lines, file, ctx, collector, sink);
    for(const extension &item : collector.sorted())
        sink.on_extension(item);
    sink.finish();
}

bool refuse_document(parse_context &context, const source_location &at, const std::string &reason)
{
    context.log.log(level::error, diagnostic_code::xml_parse_error, at, "urdf parse error: " + reason);
    return false;
}

// Ungraded by the document-validity setting: a reference XML 1.0 forbids makes the document malformed, as a parse
// failure does.
bool document_admitted(std::string_view source, const pugi::xml_parse_result &parsed, parse_context &context)
{
    if(!parsed)
        return refuse_document(context, detail::offset_location(source, parsed.offset, context.document), detail::parse_failure(source, parsed.description()));
    const std::optional<detail::forbidden_reference> hit = detail::find_forbidden_reference(source);
    if(hit)
        return refuse_document(context, detail::offset_location(source, hit->offset, context.document), detail::forbidden_reference_message(*hit));
    return true;
}

bool origins_aligned(const pugi::xml_document &doc, const detail::line_index &lines, parse_context &context)
{
    if(!context.origins || context.origins->get().align(doc))
        return true;
    context.log.log(level::error, diagnostic_code::xacro_structural_error, detail::node_location(robot_root(doc), lines, context.document),
                    "the asset references of the expanded document are not the ones recorded while expanding it, so the file each was written in is not known");
    return false;
}

void read_document(std::string_view source, parse_context &context, erased_sink &sink)
{
    const std::optional<std::string> converted = detail::converted_document(source);
    if(converted)
        source = *converted;
    pugi::xml_document doc;
    const unsigned flags = pugi::parse_default | pugi::parse_comments | pugi::parse_ws_pcdata;
    const pugi::xml_parse_result parsed = doc.load_buffer(source.data(), source.size(), flags);
    if(!document_admitted(source, parsed, context))
        return;
    const detail::line_index lines(source);
    if(!origins_aligned(doc, lines, context))
        return;
    const std::filesystem::path &file = context.document;
    if(!detail::run_strictness(doc, lines, file, context) && context.strict == strictness::fail)
        return;
    if(!detail::check_expanded_names(doc, lines, file, context))
        return;
    const pugi::xml_node robot = robot_root(doc);
    if(detail::check_identity(robot, lines, file, context))
        emit_robot(robot, lines, file, context, sink);
}

}

void basic_parser<urdf_reader>::parse_erased(std::string_view source, erased_sink &sink)
{
    detail::showing_context showing(m_context);
    if(detail::shown_names(m_context.sources).empty())
        return read_document(source, showing.context(), sink);
    detail::showing_record_sink records(m_context.sources, sink);
    read_document(source, showing.context(), records);
}

}
