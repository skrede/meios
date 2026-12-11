#include "value_builder.h"
#include "contained_sink.h"
#include "document_breaks.h"
#include "document_reader.h"
#include "document_encoding.h"

#include "meios/xacro/value.h"

#include "meios/diagnostic/level.h"
#include "meios/diagnostic/diagnostic_code.h"

#include <yaml-cpp/parser.h>
#include <yaml-cpp/exceptions.h>

#include <string>
#include <cstddef>
#include <cstdint>
#include <istream>
#include <sstream>
#include <optional>
#include <exception>
#include <string_view>

namespace meios::detail
{
namespace
{

yaml_outcome over_byte_ceiling(log_sink &log, const source_location &at)
{
    log.log(level::error, diagnostic_code::expansion_budget_exceeded, at, "the evaluator's byte ceiling was reached; this load cannot continue");
    return yaml_outcome{std::nullopt, yaml_failure::exhausted};
}

yaml_outcome refused(log_sink &log, const source_location &at, const std::string &why)
{
    log.log(level::error, diagnostic_code::expression_error, at, why);
    return yaml_outcome{std::nullopt, yaml_failure::refused};
}

// The five-argument entry lends no evaluator, so a unit-tagged operand that is not a numeric literal declines there.
struct declining_operands final : unit_operand_evaluator
{
    unit_operand evaluate(std::string_view) const override
    {
        return unit_operand{0.0, unit_operand_answer::declined};
    }
};

struct character
{
    std::uint32_t point;
    std::size_t length;
};

character character_at(std::string_view text, std::size_t at)
{
    const std::uint8_t lead  = static_cast<std::uint8_t>(text[at]);
    const std::size_t length = lead < 0x80u ? 1 : lead < 0xE0u ? 2 : lead < 0xF0u ? 3 : 4;
    std::uint32_t point      = length == 1 ? lead : lead & (0x7Fu >> length);
    for(std::size_t one = 1; one < length && at + one < text.size(); ++one)
        point = (point << 6) | (static_cast<std::uint8_t>(text[at + one]) & 0x3Fu);
    return character{point, length};
}

// Next line falls in the C1 range yet never reaches this scan: it has been read as a line break before it.
bool is_refused(std::uint32_t point)
{
    const bool c0 = point < 0x20u && point != '\t' && point != '\n' && point != '\r';
    const bool c1 = point >= 0x7Fu && point <= 0x9Fu;
    return c0 || c1 || point == 0xFFFEu || point == 0xFFFFu;
}

std::string refusal_named(std::uint32_t point, std::size_t line, std::size_t column)
{
    constexpr std::string_view digits = "0123456789ABCDEF";
    std::string held                  = point >= 0xFFFEu ? "noncharacter U+" : "control character U+";
    for(std::int32_t shift = 12; shift >= 0; shift -= 4)
        held += digits[(point >> shift) & 0xFu];
    return "the auxiliary document does not parse: it holds the " + held + " at line " + std::to_string(line) + ", column " + std::to_string(column);
}

// Columns count characters, not bytes, so a document names the same place in every encoding it arrives in.
std::optional<std::string> character_refusal(std::string_view text)
{
    std::size_t line   = 1;
    std::size_t column = 1;
    for(std::size_t at = 0; at < text.size();)
    {
        const character one = character_at(text, at);
        if(is_refused(one.point))
            return refusal_named(one.point, line, column);
        line += one.point == '\n' ? 1 : 0;
        column = one.point == '\n' ? 1 : column + 1;
        at += one.length;
    }
    return std::nullopt;
}

yaml_outcome read_events(std::istream &in, value_builder &builder, log_sink &log, const source_location &at)
{
    YAML::Parser reader(in);
    if(!reader.HandleNextDocument(builder))
        return yaml_outcome{builder.result(), yaml_failure::none};
    if(reader)
        return refused(log, at, "the auxiliary document holds more than one document");
    return yaml_outcome{builder.result(), yaml_failure::none};
}

// The seam hands over bytes and never a path, so nothing here opens, resolves or names a file.
yaml_outcome read_document(std::string_view bytes, const evaluator_limits &limits, evaluator_counters &counters, log_sink &log, const source_location &at,
                           const unit_operand_evaluator &operands)
{
    if(bytes.size() > limits.bytes - counters.bytes)
        return over_byte_ceiling(log, at);
    counters.bytes += bytes.size();
    const breaks_read read = line_breaks_read(utf8_text(bytes));
    if(const std::optional<std::string> why = character_refusal(read.text))
        return refused(log, at, *why);
    std::istringstream in{parser_input(read.text)};
    value_builder builder(limits, counters, log, at, read.text, read.separators, operands);
    return read_events(in, builder, log, at);
}

// Nothing raised beneath this call may leave it: the module returns an outcome and the third-party parser
// drives the walk. parse_stopped derives from nothing, so only its own handler takes it.
yaml_outcome contained_parse(std::string_view bytes, const evaluator_limits &limits, evaluator_counters &counters, log_sink &log, const source_location &at,
                             const unit_operand_evaluator &operands)
{
    try
    {
        return read_document(bytes, limits, counters, log, at, operands);
    }
    catch(const parse_stopped &stop)
    {
        return yaml_outcome{std::nullopt, stop.why};
    }
    catch(const YAML::Exception &bad)
    {
        return refused(log, at, "the auxiliary document does not parse: " + std::string(bad.what()));
    }
    catch(const std::exception &bad)
    {
        return refused(log, at, "the auxiliary document could not be read: " + std::string(bad.what()));
    }
    catch(...)
    {
        return refused(log, at, "the auxiliary document could not be read");
    }
}

}

yaml_outcome yaml_document_reader::parse(std::string_view bytes, const evaluator_limits &limits, evaluator_counters &counters, log_sink &log, const source_location &at) const
{
    return parse_with_evaluator(bytes, limits, counters, log, at, declining_operands{});
}

yaml_outcome yaml_document_reader::parse_with_evaluator(std::string_view bytes, const evaluator_limits &limits, evaluator_counters &counters, log_sink &log, const source_location &at,
                                                        const unit_operand_evaluator &operands) const
{
    contained_sink guarded(log);
    return contained_parse(bytes, limits, counters, guarded, at, operands);
}

}
