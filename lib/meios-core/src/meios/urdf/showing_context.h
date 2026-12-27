#ifndef HPP_GUARD_MEIOS_URDF_SHOWING_CONTEXT_H
#define HPP_GUARD_MEIOS_URDF_SHOWING_CONTEXT_H

#include "meios/urdf/parse_context.h"

#include "meios/io/unpacked_display.h"

namespace meios::detail
{

// A context's log is a reference it is built with, so a caller's document is read over a copy whose log names the entry
// of an unpacked file. The one member a parse writes goes back to the caller however the parse ends.
class showing_context
{
public:
    explicit showing_context(parse_context &caller)
            : m_caller(caller)
            , m_log(caller.sources, caller.log)
            , m_context{caller.sources, caller.eval,     m_log,           caller.on_missing,    caller.topology, caller.materials,
                        caller.strict,  caller.document, caller.withheld, caller.package_roots, caller.includes, caller.origins}
    {
    }

    showing_context(const showing_context &)            = delete;
    showing_context &operator=(const showing_context &) = delete;

    ~showing_context()
    {
        m_caller.withheld = m_context.withheld;
    }

    parse_context &context()
    {
        return m_context;
    }

private:
    parse_context &m_caller;
    showing_log_sink m_log;
    parse_context m_context;
};

}

#endif
