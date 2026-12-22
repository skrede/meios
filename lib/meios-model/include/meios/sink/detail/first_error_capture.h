#ifndef HPP_GUARD_MEIOS_MODEL_SINK_DETAIL_FIRST_ERROR_CAPTURE_H
#define HPP_GUARD_MEIOS_MODEL_SINK_DETAIL_FIRST_ERROR_CAPTURE_H

#include "meios/diagnostic/level.h"
#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/diagnostic_code.h"
#include "meios/diagnostic/source_location.h"
#include "meios/diagnostic/operation_failure.h"

#include <string>
#include <optional>

namespace meios::detail
{

// Keeps the location of the first located error, so load() can report where a topology failure originated.
class first_error_capture final : public log_sink
{
public:
    using log_sink::log;

    first_error_capture(log_sink &target, std::optional<source_location> &first)
            : m_target(target)
            , m_first(first)
    {
    }

    void log(level lvl, const std::string &message) override
    {
        m_target.log(lvl, message);
    }

    void log(level lvl, const source_location &location, const std::string &message) override
    {
        if(lvl == level::error && !m_first)
            m_first = location;
        m_target.log(lvl, location, message);
    }

    void log(level lvl, diagnostic_code code, const source_location &location, const std::string &message) override
    {
        if(lvl == level::error && !m_first)
            m_first = location;
        m_target.log(lvl, code, location, message);
    }

    void log(level lvl, diagnostic_code code, const source_location &location, const operation_failure &cause, const std::string &message) override
    {
        if(lvl == level::error && !m_first)
            m_first = location;
        m_target.log(lvl, code, location, cause, message);
    }

private:
    log_sink &m_target;
    std::optional<source_location> &m_first;
};

}

#endif
