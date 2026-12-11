#include "deferred_message.h"

#include "meios/diagnostic/level.h"
#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/diagnostic_code.h"
#include "meios/diagnostic/expansion_error.h"
#include "meios/diagnostic/source_location.h"
#include "meios/diagnostic/operation_failure.h"

#include <string>
#include <vector>
#include <utility>
#include <optional>
#include <string_view>

namespace meios::detail
{

namespace
{

std::string place(const source_location &at)
{
    return at.file.generic_string() + ':' + std::to_string(at.line);
}

std::string level_clause(std::string_view name, const source_location &defined, const std::optional<source_location> &read)
{
    std::string clause = " when evaluating '" + std::string(name) + "' (defined at " + place(defined) + ')';
    if(read)
        clause += ", read at " + place(*read);
    return clause;
}

}

void emit_record(log_sink &sink, const held_record &record)
{
    if(!record.where)
        sink.log(record.lvl, record.message);
    else if(!record.code)
        sink.log(record.lvl, *record.where, record.message);
    else if(record.cause)
        sink.log(record.lvl, *record.code, *record.where, *record.cause, record.message);
    else
        sink.log(record.lvl, *record.code, *record.where, record.message);
}

record_buffer::record_buffer()
        : m_held()
{
}

void record_buffer::log(level lvl, const std::string &message)
{
    m_held.push_back(held_record{lvl, std::nullopt, std::nullopt, std::nullopt, message});
}

void record_buffer::log(level lvl, const source_location &where, const std::string &message)
{
    m_held.push_back(held_record{lvl, std::nullopt, where, std::nullopt, message});
}

void record_buffer::log(level lvl, diagnostic_code code, const source_location &where, const std::string &message)
{
    m_held.push_back(held_record{lvl, code, where, std::nullopt, message});
}

void record_buffer::log(level lvl, diagnostic_code code, const source_location &where, const operation_failure &cause, const std::string &message)
{
    m_held.push_back(held_record{lvl, code, where, cause, message});
}

const std::vector<held_record> &record_buffer::records() const
{
    return m_held;
}

deferred_level_sink::deferred_level_sink(log_sink &reader)
        : m_reader(reader)
        , m_refusal()
{
}

void deferred_level_sink::log(level lvl, const std::string &message)
{
    if(lvl == level::error)
        hold(held_record{lvl, std::nullopt, std::nullopt, std::nullopt, message});
    else
        m_reader.log(lvl, message);
}

void deferred_level_sink::log(level lvl, const source_location &where, const std::string &message)
{
    if(lvl == level::error)
        hold(held_record{lvl, std::nullopt, where, std::nullopt, message});
    else
        m_reader.log(lvl, where, message);
}

void deferred_level_sink::log(level lvl, diagnostic_code code, const source_location &where, const std::string &message)
{
    if(lvl == level::error)
        hold(held_record{lvl, code, where, std::nullopt, message});
    else
        m_reader.log(lvl, code, where, message);
}

void deferred_level_sink::log(level lvl, diagnostic_code code, const source_location &where, const operation_failure &cause, const std::string &message)
{
    if(lvl == level::error)
        hold(held_record{lvl, code, where, cause, message});
    else
        m_reader.log(lvl, code, where, cause, message);
}

void deferred_level_sink::hold(held_record refusal)
{
    if(!m_refusal)
        m_refusal = std::move(refusal);
}

std::optional<expansion_error> deferred_level_sink::report(std::string_view name, const source_location &defined, const std::optional<source_location> &read) const
{
    if(!m_refusal)
        return std::nullopt;
    held_record composed = *m_refusal;
    composed.message += level_clause(name, defined, read);
    emit_record(m_reader, composed);
    if(!composed.where || !composed.code)
        return std::nullopt;
    return expansion_error{*composed.where, composed.message, *composed.code, composed.cause};
}

}
