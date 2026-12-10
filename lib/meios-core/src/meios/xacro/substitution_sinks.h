#ifndef HPP_GUARD_MEIOS_XACRO_SUBSTITUTION_SINKS_H
#define HPP_GUARD_MEIOS_XACRO_SUBSTITUTION_SINKS_H

#include "substitution_detail.h"

#include "meios/diagnostic/level.h"
#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/diagnostic_code.h"
#include "meios/diagnostic/expansion_error.h"
#include "meios/diagnostic/source_location.h"
#include "meios/diagnostic/operation_failure.h"

#include <string>
#include <vector>
#include <optional>

namespace meios::detail
{

// The policy layer decides each record's fate: an error is replayed loud, an unsupported one under leniency dropped.
class capture_sink final : public log_sink
{
    // A record replays through the overload it arrived on, so replay never invents a location or a code.
    struct buffered
    {
        level lvl;
        std::optional<diagnostic_code> code;
        std::optional<source_location> where;
        std::string message;
        std::optional<operation_failure> cause;
    };

public:
    using log_sink::log;

    void log(level lvl, const std::string &message) override
    {
        m_records.push_back({lvl, std::nullopt, std::nullopt, message, std::nullopt});
    }

    void log(level lvl, const source_location &where, const std::string &message) override
    {
        m_records.push_back({lvl, std::nullopt, where, message, std::nullopt});
    }

    void log(level lvl, diagnostic_code code, const source_location &where, const std::string &message) override
    {
        m_records.push_back({lvl, code, where, message, std::nullopt});
    }

    void log(level lvl, diagnostic_code code, const source_location &where, const operation_failure &cause, const std::string &message) override
    {
        m_records.push_back({lvl, code, where, message, cause});
    }

    void replay(log_sink &sink) const
    {
        for(const buffered &entry : m_records)
            replay_one(entry, sink);
    }

    void replay_notices(log_sink &sink) const
    {
        for(const buffered &entry : m_records)
        {
            if(entry.lvl != level::error)
                replay_one(entry, sink);
        }
    }

private:
    std::vector<buffered> m_records;

    static void replay_one(const buffered &entry, log_sink &sink)
    {
        if(!entry.where)
            sink.log(entry.lvl, entry.message);
        else if(!entry.code)
            sink.log(entry.lvl, *entry.where, entry.message);
        else if(entry.cause)
            sink.log(entry.lvl, *entry.code, *entry.where, *entry.cause, entry.message);
        else
            sink.log(entry.lvl, *entry.code, *entry.where, entry.message);
    }
};

// A location naming no file is no location, so a coded record without one is anchored and keeps its code. Only a
// message-only error is typed, so the latch beneath returns it as the cause; a warning stays uncoded, because
// claims_from clears a completeness bit per record code regardless of level.
class relocating_sink final : public log_sink
{
public:
    using log_sink::log;

    relocating_sink(log_sink &inner, const source_location &at)
            : m_inner(inner)
            , m_at(at)
    {
    }

    void log(level lvl, const std::string &message) override
    {
        if(lvl == level::error)
            m_inner.log(lvl, diagnostic_code::expression_error, m_at, message);
        else if(lvl == level::warn)
            m_inner.log(lvl, m_at, message);
        else
            m_inner.log(lvl, message);
    }

    void log(level lvl, const source_location &where, const std::string &message) override
    {
        m_inner.log(lvl, placed(where), message);
    }

    void log(level lvl, diagnostic_code code, const source_location &where, const std::string &message) override
    {
        m_inner.log(lvl, code, placed(where), message);
    }

    void log(level lvl, diagnostic_code code, const source_location &where, const operation_failure &cause, const std::string &message) override
    {
        m_inner.log(lvl, code, placed(where), cause, message);
    }

private:
    log_sink &m_inner;
    source_location m_at;

    const source_location &placed(const source_location &where) const
    {
        return where.file.empty() ? m_at : where;
    }
};

// Only the emitting layer knows which failure an evaluation hit, so the first coded, located error becomes the
// structured cause rather than the generic code the calling site could name.
class latching_sink final : public log_sink
{
public:
    using log_sink::log;

    explicit latching_sink(subst_ctx &ctx)
            : m_ctx(ctx)
    {
    }

    void log(level lvl, const std::string &message) override
    {
        m_ctx.log.log(lvl, message);
    }

    void log(level lvl, const source_location &where, const std::string &message) override
    {
        m_ctx.log.log(lvl, where, message);
    }

    void log(level lvl, diagnostic_code code, const source_location &where, const std::string &message) override
    {
        latch(lvl, expansion_error{where, message, code, std::nullopt});
        m_ctx.log.log(lvl, code, where, message);
    }

    void log(level lvl, diagnostic_code code, const source_location &where, const operation_failure &cause, const std::string &message) override
    {
        latch(lvl, expansion_error{where, message, code, cause});
        m_ctx.log.log(lvl, code, where, cause, message);
    }

private:
    subst_ctx &m_ctx;

    void latch(level lvl, const expansion_error &candidate)
    {
        if(lvl == level::error)
            record_terminal(m_ctx, candidate);
    }
};

}

#endif
