#ifndef HPP_GUARD_MEIOS_XACRO_EVAL_LOOP_BINDING_H
#define HPP_GUARD_MEIOS_XACRO_EVAL_LOOP_BINDING_H

#include "eval_parser.h"

#include "meios/xacro/value.h"

#include <utility>
#include <string_view>

namespace meios::detail
{

// One open loop, chained to the one around it and held by the parser rather than by the scope, so a deferred property
// read inside the loop resolves against the properties alone, as it does in xacro.
struct loop_binding
{
    std::string_view name;
    value item;
    const loop_binding *outer;
};

// Links its frame for as long as it stands and unlinks it on every way out of the loop.
class open_loop
{
public:
    open_loop(parser &owner, std::string_view name)
        : m_parser(owner), m_binding{name, value{}, owner.loops}
    {
        m_parser.loops = &m_binding;
    }

    open_loop(const open_loop &) = delete;
    open_loop &operator=(const open_loop &) = delete;

    ~open_loop() { m_parser.loops = m_binding.outer; }

    void bind(value item) { m_binding.item = std::move(item); }

private:
    parser &m_parser;
    loop_binding m_binding;
};

// A loop variable hides every other reading of its name, so each reader of a name asks this first.
bool loop_binds(const parser &p, std::string_view name);

// Both read the innermost loop binding the name, the parser standing after the name or after the member.
value read_loop(parser &p, std::string_view name);
value read_loop_member(parser &p, std::string_view name, std::string_view member);

}

#endif
