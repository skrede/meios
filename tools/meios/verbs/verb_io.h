#ifndef HPP_GUARD_MEIOS_CLI_VERB_IO_H
#define HPP_GUARD_MEIOS_CLI_VERB_IO_H

#include "meios/diagnostic/level.h"
#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/diagnostic_code.h"
#include "meios/diagnostic/source_location.h"
#include "meios/diagnostic/operation_failure.h"

#include <string>
#include <cstddef>
#include <ostream>

namespace meios::cli
{

class counting_sink final : public log_sink
{
public:
    using log_sink::log;

    counting_sink(log_sink &inner, std::size_t &errors)
            : m_inner(inner)
            , m_errors(errors)
    {
    }

    void log(level lvl, const std::string &message) override
    {
        count(lvl);
        m_inner.log(lvl, message);
    }

    void log(level lvl, const source_location &location, const std::string &message) override
    {
        count(lvl);
        m_inner.log(lvl, location, message);
    }

    void log(level lvl, diagnostic_code code, const source_location &location, const std::string &message) override
    {
        count(lvl);
        m_inner.log(lvl, code, location, message);
    }

    void log(level lvl, diagnostic_code code, const source_location &location, const operation_failure &cause, const std::string &message) override
    {
        count(lvl);
        m_inner.log(lvl, code, location, cause, message);
    }

private:
    log_sink &m_inner;
    std::size_t &m_errors;

    void count(level lvl)
    {
        if(lvl == level::error)
            ++m_errors;
    }
};

// A verb writes its records to log and its result to out; the frontend decides from errors whether out reaches
// stdout at all.
struct verb_io
{
    log_sink &log;
    std::size_t &errors;
    std::ostream &out;
};

}

#endif
