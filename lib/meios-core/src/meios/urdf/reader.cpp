#include "urdf_detail.h"

#include "meios/urdf/urdf_reader.h"

#include "meios/records/robot_info.h"

#include "meios/model/tree.h"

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
void emit_materials(pugi::xml_node robot, std::string_view text, const std::filesystem::path &file,
                    parse_context &ctx, detail::material_table &table, Sink &sink)
{
    for(pugi::xml_node node : robot.children("material"))
        if(std::optional<material<double>> mat = detail::extract_material(node, text, file, ctx))
        {
            table.emplace(mat->name, *mat);
            sink.on_material(*mat);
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
void emit_links(pugi::xml_node robot, std::string_view text, const std::filesystem::path &file,
                parse_context &ctx, detail::material_table &table, Sink &sink)
{
    for(pugi::xml_node node : robot.children("link"))
    {
        link<double> built = detail::extract_link(node, text, file, ctx, table);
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
void emit_joints(pugi::xml_node robot, std::string_view text, const std::filesystem::path &file,
                 parse_context &ctx, Sink &sink)
{
    for(pugi::xml_node node : robot.children("joint"))
        if(std::optional<joint<double>> built = detail::extract_joint(node, text, file, ctx))
            sink.on_joint(*built);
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
        return refuse_document(context, detail::offset_location(source, parsed.offset, context.document), parsed.description());
    const std::optional<detail::forbidden_reference> hit = detail::find_forbidden_reference(source);
    if(hit)
        return refuse_document(context, detail::offset_location(source, hit->offset, context.document), detail::forbidden_reference_message(*hit));
    return true;
}

}

void basic_parser<urdf_reader>::parse_erased(std::string_view source, erased_sink &sink)
{
    pugi::xml_document doc;
    const unsigned flags = pugi::parse_default | pugi::parse_comments | pugi::parse_ws_pcdata;
    const pugi::xml_parse_result parsed = doc.load_buffer(source.data(), source.size(), flags);
    if(!document_admitted(source, parsed, m_context))
        return;
    const std::filesystem::path &file = m_context.document;
    if(!detail::run_strictness(doc, source, file, m_context) && m_context.strict == strictness::fail)
        return;
    const pugi::xml_node robot = robot_root(doc);
    if(!detail::check_identity(robot, source, file, m_context))
        return;
    sink.on_robot(
        robot_info{ std::string(robot.attribute("name").value()), {}, declared_version(robot) });
    detail::material_table table;
    emit_materials(robot, source, file, m_context, table, sink);
    emit_links(robot, source, file, m_context, table, sink);
    emit_joints(robot, source, file, m_context, sink);
    sink.finish();
}

}
