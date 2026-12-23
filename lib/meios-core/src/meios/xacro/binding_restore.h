#ifndef HPP_GUARD_MEIOS_XACRO_BINDING_RESTORE_H
#define HPP_GUARD_MEIOS_XACRO_BINDING_RESTORE_H

#include "kept_binding.h"
#include "expand_context.h"

#include <pugixml.hpp>

#include <memory>
#include <string>
#include <cstddef>
#include <optional>

namespace meios::detail
{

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

// Without an origin the binding is its own.
void keep_binding(expand_ctx &ctx, const std::string &name, const std::string &value, const std::string &held, std::optional<std::size_t> origin);

// Null where a ceiling refuses.
std::shared_ptr<const binding_marks> mark_bindings(expand_ctx &ctx, pugi::xml_node at);

// Content written elsewhere, a block or a macro's body, is inserted under the bindings it was written under. A name
// whose binding there has ended since keeps the value of the place of insertion.
bool restore_bindings(expand_ctx &ctx, pugi::xml_node at, const binding_marks &written);

// Each declaration counts as an output node, since many of them on many elements grow the output by their product.
bool declare_kept(expand_ctx &ctx, pugi::xml_node in, pugi::xml_node element);

// An element parked as a call's argument may be discarded and its content inserted, which then needs the values that
// declare_kept found for the element.
bool restore_declared(expand_ctx &ctx, pugi::xml_node parked);
bool forward_declared(expand_ctx &ctx, pugi::xml_node parked, pugi::xml_node copy);

}

#endif
