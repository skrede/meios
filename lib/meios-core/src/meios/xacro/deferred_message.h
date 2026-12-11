#ifndef HPP_GUARD_MEIOS_XACRO_DEFERRED_MESSAGE_H
#define HPP_GUARD_MEIOS_XACRO_DEFERRED_MESSAGE_H

#include "meios/diagnostic/level.h"
#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/diagnostic_code.h"
#include "meios/diagnostic/expansion_error.h"
#include "meios/diagnostic/source_location.h"
#include "meios/diagnostic/operation_failure.h"

#include <string>
#include <vector>
#include <optional>
#include <string_view>

namespace meios::detail
{

struct held_record
{
    level lvl;
    std::optional<diagnostic_code> code;
    std::optional<source_location> where;
    std::optional<operation_failure> cause;
    std::string message;
};

void emit_record(log_sink &sink, const held_record &record);

// Keeps every record back, so an attempt that is abandoned can drop what it logged.
class record_buffer final : public log_sink
{
public:
    using log_sink::log;

    record_buffer();

    void log(level lvl, const std::string &message) override;
    void log(level lvl, const source_location &where, const std::string &message) override;
    void log(level lvl, diagnostic_code code, const source_location &where, const std::string &message) override;
    void log(level lvl, diagnostic_code code, const source_location &where, const operation_failure &cause, const std::string &message) override;

    const std::vector<held_record> &records() const;

private:
    std::vector<held_record> m_held;
};

// Every record but an error passes straight to the reader; the first error is held back so each level appends where
// it was defined and read, one "when evaluating" clause per level.
class deferred_level_sink final : public log_sink
{
public:
    using log_sink::log;

    explicit deferred_level_sink(log_sink &reader);

    void log(level lvl, const std::string &message) override;
    void log(level lvl, const source_location &where, const std::string &message) override;
    void log(level lvl, diagnostic_code code, const source_location &where, const std::string &message) override;
    void log(level lvl, diagnostic_code code, const source_location &where, const operation_failure &cause, const std::string &message) override;

    // Hands the held refusal on with this level's clause, answering it as a cause when it carries a
    // code and a location; nothing was held when a deeper layer already reported elsewhere.
    std::optional<expansion_error> report(std::string_view name, const source_location &defined, const std::optional<source_location> &read) const;

private:
    log_sink &m_reader;
    std::optional<held_record> m_refusal;

    void hold(held_record refusal);
};

}

#endif
