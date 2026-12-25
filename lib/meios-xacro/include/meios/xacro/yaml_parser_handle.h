#ifndef HPP_GUARD_MEIOS_XACRO_YAML_PARSER_HANDLE_H
#define HPP_GUARD_MEIOS_XACRO_YAML_PARSER_HANDLE_H

#include "meios/xacro/value.h"
#include "meios/xacro/evaluator_limits.h"

#include "meios/diagnostic/level.h"
#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/diagnostic_code.h"
#include "meios/diagnostic/source_location.h"

#include <memory>
#include <cassert>
#include <utility>
#include <optional>
#include <string_view>

namespace meios
{

// Only an absent capability and a construct a fuller backend would read may be softened by a lenient policy; a
// malformed document and a crossed ceiling are terminal, so a hostile document leaves no partial output.
enum class yaml_failure
{
    none,
    unavailable,
    unsupported,
    refused,
    exhausted,
};

// The reason travels with the result, so a parser shared by concurrent loads keeps no failure state.
struct yaml_outcome
{
    std::optional<value> parsed;
    yaml_failure failure;
};

// A refused operand's record is already logged, so the reader adds none; a declined one it reports as it reports
// any text it cannot read.
enum class unit_operand_answer
{
    evaluated,
    refused,
    declined,
};

struct unit_operand
{
    double magnitude;
    unit_operand_answer answer;
};

// The text comes from the document, so an evaluator treats it as untrusted.
struct unit_operand_evaluator
{
    unit_operand_evaluator() = default;
    unit_operand_evaluator(const unit_operand_evaluator &) = default;
    unit_operand_evaluator &operator=(const unit_operand_evaluator &) = default;
    unit_operand_evaluator(unit_operand_evaluator &&) = default;
    unit_operand_evaluator &operator=(unit_operand_evaluator &&) = default;
    virtual ~unit_operand_evaluator() = default;

    virtual unit_operand evaluate(std::string_view text) const = 0;
};

// No evaluator opens a path: the bytes arrive from the scope's contained loader. The handle keeps no state, the
// ceilings, counters and sink arriving per call, so one parser is safe to share across concurrent loads.
class yaml_parser_handle
{
public:
    struct parser
    {
        parser() = default;
        parser(const parser &) = default;
        parser &operator=(const parser &) = default;
        parser(parser &&) = default;
        parser &operator=(parser &&) = default;
        virtual ~parser() = default;

        virtual yaml_outcome parse(std::string_view bytes, const evaluator_limits &limits,
                                   evaluator_counters &counters, log_sink &log,
                                   const source_location &at) const = 0;

        // Named apart from parse so an implementation overriding parse alone hides no overload of it; this default
        // reads no operand.
        virtual yaml_outcome parse_with_evaluator(std::string_view bytes, const evaluator_limits &limits,
                                                  evaluator_counters &counters, log_sink &log,
                                                  const source_location &at, const unit_operand_evaluator &) const
        {
            return parse(bytes, limits, counters, log, at);
        }
    };

    yaml_parser_handle() = default;
    explicit yaml_parser_handle(std::unique_ptr<parser> impl) : m_impl(std::move(impl)) {}

    yaml_parser_handle(yaml_parser_handle &&) noexcept = default;
    yaml_parser_handle &operator=(yaml_parser_handle &&) noexcept = default;
    yaml_parser_handle(const yaml_parser_handle &) = delete;
    yaml_parser_handle &operator=(const yaml_parser_handle &) = delete;

    ~yaml_parser_handle() = default;

    bool valid() const noexcept { return m_impl != nullptr; }

    yaml_outcome operator()(std::string_view bytes, const evaluator_limits &limits,
                            evaluator_counters &counters, log_sink &log,
                            const source_location &at) const
    {
        assert(valid() && "parse on a moved-from yaml_parser_handle");
        return m_impl->parse(bytes, limits, counters, log, at);
    }

    yaml_outcome operator()(std::string_view bytes, const evaluator_limits &limits,
                            evaluator_counters &counters, log_sink &log,
                            const source_location &at, const unit_operand_evaluator &operands) const
    {
        assert(valid() && "parse on a moved-from yaml_parser_handle");
        return m_impl->parse_with_evaluator(bytes, limits, counters, log, at, operands);
    }

private:
    std::unique_ptr<parser> m_impl;
};

namespace detail
{

inline yaml_outcome refuse_without_yaml_parser(log_sink &log, const source_location &at)
{
    log.log(level::error, diagnostic_code::unsupported_expression, at, "this build resolves no auxiliary document format — use eval-python");
    return yaml_outcome{ std::nullopt, yaml_failure::unavailable };
}

}

}

#endif
