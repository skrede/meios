#include "namespace_lift.h"
#include "binding_restore.h"
#include "structural_detail.h"

#include "meios/diagnostic/level.h"

#include <pugixml.hpp>

#include <string>
#include <cstddef>
#include <optional>
#include <filesystem>
#include <string_view>

namespace meios::detail
{

namespace
{

// Where nothing takes the lift, a binding written on an enclosing element is what the content would inherit.
std::optional<std::string> kept_value(const expand_ctx &ctx, std::string_view name)
{
    for(std::size_t i = ctx.kept.size(); i > (ctx.lift_onto ? ctx.kept_written : 0); --i)
        if(ctx.kept[i - 1].name == name)
            return ctx.kept[i - 1].value;
    return std::nullopt;
}

void warn_conflict(expand_ctx &ctx, pugi::xml_node from, pugi::xml_attribute held, const std::string &value)
{
    ctx.log.log(level::warn, locate(ctx, from),
                "namespace prefix '" + std::string(std::string_view(held.name()).substr(6)) + "' is already bound to \"" + held.value() + "\" on <" + ctx.lift_onto.name() +
                        ">, so its declaration as \"" + value + "\" here is written on each element the include or macro inserts");
}

void lift_one(expand_ctx &ctx, pugi::xml_node from, const char *name, const std::string &value)
{
    const pugi::xml_attribute held = ctx.lift_onto.attribute(name);
    if(ctx.lift_onto && !held)
        ctx.lift_onto.append_attribute(name).set_value(value.c_str());
    if(held && held.value() != value)
        warn_conflict(ctx, from, held, value);
    std::optional<std::string> around = kept_value(ctx, name);
    if(!around && held)
        around = held.value();
    if(around && *around != value)
        keep_binding(ctx, name, value, *around, std::nullopt);
}

bool read_wrapper_attributes(expand_ctx &ctx, pugi::xml_node from, const std::filesystem::path &document, std::string_view evaluated_elsewhere)
{
    std::size_t attr_index = 0;
    for(pugi::xml_attribute attr : from.attributes())
    {
        const std::string_view name = attr.name();
        if(!xacro_qualified(name) && name != evaluated_elsewhere)
        {
            bool ok                 = true;
            const std::string what  = "attribute '" + std::string(name) + "'";
            const std::string value = written_text(ctx, from, what, substitute_attr(ctx, from, attr.value(), document, ok, attr_index), ok);
            if(!ok)
                return false;
            if(name.starts_with("xmlns:") && !xacro_declaration(name))
                lift_one(ctx, from, attr.name(), value);
        }
        ++attr_index;
    }
    return true;
}

}

lift_target::lift_target(expand_ctx &ctx, pugi::xml_node onto)
        : m_ctx(ctx)
        , m_written(ctx.kept_written)
        , m_enclosing(ctx.lift_onto)
{
    m_ctx.lift_onto = onto;
    if(onto)
        m_ctx.kept_written = ctx.kept.size();
}

lift_target::~lift_target()
{
    m_ctx.lift_onto    = m_enclosing;
    m_ctx.kept_written = m_written;
}

bool expand_wrapper(expand_ctx &ctx, pugi::xml_node wrapper, pugi::xml_node out, const std::filesystem::path &document, std::string_view evaluated_elsewhere)
{
    const kept_scope current(ctx);
    return read_wrapper_attributes(ctx, wrapper, document, evaluated_elsewhere) && process_children(ctx, wrapper, out, document);
}

std::optional<std::string> target_namespace(expand_ctx &ctx, pugi::xml_node root, pugi::xml_attribute written, const std::filesystem::path &document, bool &ok)
{
    if(std::string_view(written.value()).empty())
        return std::nullopt;
    std::string uri = written_text(ctx, root, "namespace", substitute_attr(ctx, root, written.value(), document, ok, attr_dom_index(root, written.name())), ok);
    if(!ok)
        return std::nullopt;
    return uri;
}

void declare_default_namespace(pugi::xml_node root, const std::string &uri)
{
    pugi::xml_attribute declared = root.attribute("xmlns");
    if(!declared)
        declared = root.append_attribute("xmlns");
    declared.set_value(uri.c_str());
}

}
