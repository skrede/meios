#include "value_builder.h"
#include "contained_sink.h"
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

bool is_refused_control(std::uint8_t byte)
{
    return byte < 0x20u && byte != '\t' && byte != '\n' && byte != '\r';
}

std::string control_named(std::uint8_t byte, std::size_t line, std::size_t column)
{
    constexpr std::string_view digits = "0123456789ABCDEF";
    return "the auxiliary document does not parse: it holds the control character U+00" + std::string(1, digits[byte >> 4]) + digits[byte & 0xFu] + " at line " + std::to_string(line) +
            ", column " + std::to_string(column);
}

// Columns count characters, not bytes, so a document names the same place in every encoding it arrives in.
std::optional<std::string> control_refusal(std::string_view text)
{
    std::size_t line   = 1;
    std::size_t column = 1;
    for(const char one : text)
    {
        const std::uint8_t byte = static_cast<std::uint8_t>(one);
        if(is_refused_control(byte))
            return control_named(byte, line, column);
        line += byte == '\n' ? 1 : 0;
        column = byte == '\n' ? 1 : (byte & 0xC0u) == 0x80u ? column : column + 1;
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

// The seam hands over bytes and never a path, so nothing here opens, resolves or names a file;
// the byte ceiling is charged before the parser is given anything to read.
yaml_outcome read_document(std::string_view bytes, const evaluator_limits &limits, evaluator_counters &counters, log_sink &log, const source_location &at)
{
    if(bytes.size() > limits.bytes - counters.bytes)
        return over_byte_ceiling(log, at);
    counters.bytes += bytes.size();
    const std::string text = utf8_text(bytes);
    if(const std::optional<std::string> why = control_refusal(text))
        return refused(log, at, *why);
    std::istringstream in{parser_input(text)};
    value_builder builder(limits, counters, log, at, text);
    return read_events(in, builder, log, at);
}

// Nothing raised beneath this call may leave it: the module's contract is a returned outcome and
// the third-party parser drives the walk. The stop type derives from nothing and keeps the first
// handler, which is what keeps the catch-all off it.
yaml_outcome contained_parse(std::string_view bytes, const evaluator_limits &limits, evaluator_counters &counters, log_sink &log, const source_location &at)
{
    try
    {
        return read_document(bytes, limits, counters, log, at);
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
    contained_sink guarded(log);
    return contained_parse(bytes, limits, counters, guarded, at);
}

}
