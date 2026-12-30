#ifndef HPP_GUARD_MEIOS_SDF_READING_CONTEXT_H
#define HPP_GUARD_MEIOS_SDF_READING_CONTEXT_H

#include "meios/sdf/sdf_context.h"

#include "meios/urdf/parse_context.h"

#include "meios/xacro/core_evaluator.h"

#include "meios/io/unpacked_display.h"

#include "meios/detail/asset_origins.h"

#include <optional>
#include <functional>

namespace meios::detail
{

// The readers of values and assets are shared with URDF and take its context, which holds more than SDF has a setting for.
// The log names the entry of an unpacked file, and the one member a parse writes goes back to the caller however it ends.
class reading_context
{
public:
    reading_context(sdf_context &caller, std::optional<std::reference_wrapper<asset_origins>> origins)
            : m_caller(caller)
            , m_eval()
            , m_log(caller.sources, caller.log)
            , m_context{caller.sources, m_eval,          m_log,           caller.on_missing,    topology_policy::warn, material_policy::warn,
                        caller.strict,  caller.document, caller.withheld, caller.package_roots, include_options(),     origins}
    {
    }

    reading_context(const reading_context &)            = delete;
    reading_context &operator=(const reading_context &) = delete;

    ~reading_context()
    {
        m_caller.withheld = m_context.withheld;
    }

    parse_context &context()
    {
        return m_context;
    }

private:
    sdf_context &m_caller;
    core_evaluator m_eval;
    showing_log_sink m_log;
    parse_context m_context;
};

}

#endif
