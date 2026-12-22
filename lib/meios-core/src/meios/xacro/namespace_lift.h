#ifndef HPP_GUARD_MEIOS_XACRO_NAMESPACE_LIFT_H
#define HPP_GUARD_MEIOS_XACRO_NAMESPACE_LIFT_H

#include "expand_context.h"

#include "meios/detail/xacro_names.h"

#include <pugixml.hpp>

#include <string>
#include <cstddef>
#include <optional>
#include <filesystem>
#include <string_view>

namespace meios::detail
{

// An empty handle drops lifted declarations: a conditional and a block inserted by its content leave no element of
// their own. An element of the output carries the kept bindings above it, so its children repeat none of them.
class lift_target
{
public:
    lift_target(expand_ctx &ctx, pugi::xml_node onto);
    lift_target(const lift_target &)            = delete;
    lift_target &operator=(const lift_target &) = delete;
    ~lift_target();

private:
    expand_ctx &m_ctx;
    std::size_t m_written;
    pugi::xml_node m_enclosing;
};

// Drops the bindings kept under it.
class kept_scope
{
public:
    explicit kept_scope(expand_ctx &ctx);
    kept_scope(const kept_scope &)            = delete;
    kept_scope &operator=(const kept_scope &) = delete;
    ~kept_scope();

private:
    expand_ctx &m_ctx;
    std::size_t m_count;
};

// Content written before the bindings from `since` on were kept, a call's block or a macro the call names, is inserted
// under what those bindings hid.
bool restore_bindings(expand_ctx &ctx, pugi::xml_node at, std::size_t since);

// Each declaration counts as an output node, since many of them on many elements grow the output by their product.
bool declare_kept(expand_ctx &ctx, pugi::xml_node in, pugi::xml_node element);

// Inserts the children of an included root or a macro definition. Each attribute is evaluated in document order and
// discarded, except an xacro one and `evaluated_elsewhere` (a definition's params, whose defaults every call
// evaluates). Other namespace declarations go to the lift target; one it already binds to another value is written on
// each inserted element instead, with a warning at `wrapper`, so the content keeps the URI its own file gave it.
bool expand_wrapper(expand_ctx &ctx, pugi::xml_node wrapper, pugi::xml_node out, const std::filesystem::path &document, std::size_t since,
                    std::string_view evaluated_elsewhere = {});

// Absent where the attribute is absent or empty; read before anything under the root, as the root's own attributes are.
std::optional<std::string> target_namespace(expand_ctx &ctx, pugi::xml_node root, pugi::xml_attribute written, const std::filesystem::path &document, bool &ok);

void declare_default_namespace(pugi::xml_node root, const std::string &uri);

}

#endif
