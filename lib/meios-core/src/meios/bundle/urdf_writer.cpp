#include "writer_detail.h"
#include "extension_detail.h"

#include "meios/bundle/urdf_writer.h"

#include "meios/records/extension.h"

#include "meios/diagnostic/level.h"
#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/diagnostic_code.h"
#include "meios/diagnostic/source_location.h"

#include <pugixml.hpp>

#include <map>
#include <set>
#include <memory>
#include <string>
#include <vector>
#include <cstddef>
#include <utility>
#include <optional>
#include <functional>
#include <string_view>

namespace meios
{

struct urdf_writer::document
{
    pugi::xml_document doc;
    pugi::xml_node root;
    detail::axis_map axes;
};

namespace
{

source_location located(const source_location &loc, const std::string &bundle_name)
{
    return loc.file.empty() ? source_location{ bundle_name, 0, 0 } : loc;
}

// A planner has rewritten each reference that resolved, so none is stranded behind one.
emit_status judged(pugi::xml_node root, const std::vector<reference_record> &refs, bool planned, const source_location &at, log_sink &log)
{
    if(const std::optional<std::string> holder = detail::unencodable_holder(root))
    {
        log.log(level::error, at, *holder + " holds a character XML 1.0 cannot encode");
        return emit_status::xml_unencodable;
    }
    std::optional<std::string> fault = detail::scratch_holder(root);
    if(!fault && !planned)
        fault = detail::stranded_reference(refs);
    if(!fault)
        return emit_status::ok;
    log.log(level::error, diagnostic_code::unwritable_model, at, *fault + "; pass the sources to flatten to have references and extensions name it as package://");
    return emit_status::unwritable;
}

}

urdf_writer::urdf_writer(std::ostream &out, log_sink &log)
    : m_out(out), m_log(log), m_bundle_name(), m_result{ emit_status::ok, 0, 0 },
      m_doc(std::make_unique<document>()), m_refs(), m_extensions(), m_plan_cb()
{}

urdf_writer::urdf_writer(std::ostream &out, log_sink &log, std::string bundle_name,
                         reference_planner plan_cb)
    : m_out(out), m_log(log), m_bundle_name(std::move(bundle_name)),
      m_result{ emit_status::ok, 0, 0 }, m_doc(std::make_unique<document>()), m_refs(),
      m_extensions(), m_plan_cb(std::move(plan_cb))
{}

urdf_writer::~urdf_writer() = default;

void urdf_writer::warn_empty(const std::string &name)
{
    if(name.empty())
        m_log.log(level::warn, "emitting a record with an empty name");
}

void urdf_writer::on_robot(const robot_info &robot)
{
    warn_empty(robot.name);
    m_doc->root = m_doc->doc.append_child("robot");
    detail::set_record_text(m_doc->root.append_attribute("name"), robot.name);
    if(robot.version)
        detail::set_record_text(m_doc->root.append_attribute("version"), *robot.version);
}

void urdf_writer::on_material(const material<double> &mat)
{
    warn_empty(mat.name);
    detail::append_material(m_doc->root, mat, m_refs);
}

void urdf_writer::on_link(const link<double> &node)
{
    warn_empty(node.name);
    detail::append_link(m_doc->root, node, m_refs);
    if(const std::size_t lost = detail::frictions_of(node); lost > 0)
        m_log.log(level::warn, diagnostic_code::undelivered_data, node.origin_loc.value_or(source_location{ m_bundle_name, 0, 0 }),
                  "leaving out the friction of " + std::to_string(lost) + (lost == 1 ? " collision" : " collisions") + " of link '" + node.name + "', which URDF cannot hold");
}

void urdf_writer::on_joint(const joint<double> &edge)
{
    warn_empty(edge.name);
    if(const std::optional<detail::joint_refusal> refusal = detail::joint_fault(edge))
    {
        m_log.log(level::error, refusal->code, edge.origin_loc.value_or(source_location{ m_bundle_name, 0, 0 }), refusal->reason);
        m_result.status = emit_status::unwritable;
        return;
    }
    detail::append_joint(m_doc->root, edge);
    m_doc->axes.emplace(edge.name, edge.axis);
}

void urdf_writer::on_extension(const extension &item)
{
    if(const std::optional<std::string> fault = detail::extension_fault(item))
        refuse(item, *fault);
    else
        m_extensions.push_back(item);
}

void urdf_writer::on_floating_root(const floating_root<double> &item)
{
    m_log.log(level::error, diagnostic_code::unwritable_model, item.origin_loc.value_or(source_location{ m_bundle_name, 0, 0 }),
              "link '" + item.link + "' floats freely, and URDF cannot hold its place in the world");
    m_result.status = emit_status::unwritable;
}

void urdf_writer::refuse(const extension &item, const std::string &reason)
{
    m_log.log(level::error, diagnostic_code::unwritable_model, located(item.loc, m_bundle_name),
              "cannot write the extension " + detail::describe_extension(item) + ": " + reason);
    m_result.status = emit_status::unwritable;
}

void urdf_writer::apply_rewrite()
{
    if(!m_plan_cb.valid())
        return;
    const std::map<std::string, std::string> remap = m_plan_cb(m_refs);
    detail::rewrite_references(m_doc->root, remap);
}

void urdf_writer::warn_unplaced(const extension &item)
{
    m_log.log(level::warn, diagnostic_code::unwritable_model, located(item.loc, m_bundle_name),
              "skipping the extension " + detail::describe_extension(item) + " at "
                  + detail::describe_anchor(item.anchor) + ": no element of the written file reads back at that anchor");
}

// Placed after the rewrite, so extension content is written exactly as delivered; every host is found before any
// extension is appended, so no extension is ever taken for a standard element.
void urdf_writer::place_extensions()
{
    std::vector<std::pair<pugi::xml_node, std::reference_wrapper<const extension>>> placed;
    std::map<pugi::xml_node, std::set<std::pair<std::string_view, std::string_view>>> taken;
    for(const extension &item : m_extensions)
    {
        const pugi::xml_node host = detail::host_element(m_doc->root, item.anchor, m_doc->axes);
        if(!host)
            warn_unplaced(item);
        else if(item.kind == extension_kind::attribute && !taken[host].emplace(item.ns, item.local).second)
            refuse(item, "another extension writes the same attribute on that element");
        else
            placed.emplace_back(host, item);
    }
    detail::prefix_map prefixes;
    for(const auto &[host, item] : placed)
        detail::assign_prefixes(item, prefixes);
    detail::declare_prefixes(m_doc->root, prefixes);
    for(const auto &[host, item] : placed)
        detail::append_extension(host, item, prefixes);
}

void urdf_writer::finish()
{
    if(m_result.status == emit_status::unwritable)
        return;
    apply_rewrite();
    place_extensions();
    if(m_result.status == emit_status::unwritable)
        return;
    m_result.assets_seen = m_refs.size();
    m_result.status = judged(m_doc->root, m_refs, m_plan_cb.valid(), { m_bundle_name, 0, 0 }, m_log);
    if(m_result.status == emit_status::ok)
        detail::save_document(m_doc->doc, m_out);
}

const emit_result &urdf_writer::status() const
{
    return m_result;
}

}
