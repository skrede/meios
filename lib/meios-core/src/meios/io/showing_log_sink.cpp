#include "meios/io/unpacked_display.h"

#include <string>

namespace meios::detail
{

showing_log_sink::showing_log_sink(const source_stack &sources, log_sink &inner)
        : m_inner(inner)
        , m_sources(sources)
{
}

void showing_log_sink::log(level lvl, const std::string &message)
{
    m_inner.log(lvl, shown_names(m_sources).text(message));
}

void showing_log_sink::log(level lvl, const source_location &location, const std::string &message)
{
    const shown_names names(m_sources);
    m_inner.log(lvl, names.location(location), names.text(message));
}

void showing_log_sink::log(level lvl, diagnostic_code code, const source_location &location, const std::string &message)
{
    const shown_names names(m_sources);
    m_inner.log(lvl, code, names.location(location), names.text(message));
}

void showing_log_sink::log(level lvl, diagnostic_code code, const source_location &location, const operation_failure &cause, const std::string &message)
{
    const shown_names names(m_sources);
    m_inner.log(lvl, code, names.location(location), cause, names.text(message, cause));
}

}
