#include "namespace_lift.h"
#include "binding_restore.h"
#include "structural_detail.h"

#include <pugixml.hpp>

#include <string>
#include <cstddef>
#include <filesystem>

namespace meios::detail
{

namespace
{

bool copy_attributes(expand_ctx &ctx, pugi::xml_node in, pugi::xml_node element, const std::filesystem::path &document)
{
    std::size_t attr_index = 0;
    for(pugi::xml_attribute attr : in.attributes())
    {
        if(xacro_qualified(attr.name()))
        {
            ++attr_index;
            continue;
        }
        bool ok = true;
        const std::string what = "attribute '" + std::string(attr.name()) + "'";
        std::string value      = written_text(ctx, in, what, substitute_attr(ctx, in, attr.value(), document, ok, attr_index), ok);
        if(!ok)
            return false;
        if(!xacro_declaration(attr.name()))
            element.append_attribute(attr.name()).set_value(value.c_str());
        ++attr_index;
    }
    return true;
}

}

bool emit_element(expand_ctx &ctx, pugi::xml_node in, const std::string &name, pugi::xml_node out,
                  const std::filesystem::path &document)
{
    if(!ctx.charge_output(in))
        return false;
    pugi::xml_node element = out.append_child(name.c_str());
    if(!copy_attributes(ctx, in, element, document) || !declare_kept(ctx, in, element))
        return false;
    const lift_target children(ctx, element);
    const emitting_scope current(ctx, emission{in, element, false});
    return process_children(ctx, in, element, document);
}

}
