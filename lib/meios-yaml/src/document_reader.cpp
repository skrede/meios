#include "value_builder.h"
#include "contained_sink.h"
#include "document_reader.h"

#include "meios/xacro/value.h"

#include "meios/diagnostic/level.h"
#include "meios/diagnostic/diagnostic_code.h"

#include <yaml-cpp/parser.h>
#include <yaml-cpp/exceptions.h>

#include <string>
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
    log.log(level::error, diagnostic_code::expansion_budget_exceeded, at,
            "the evaluator's byte ceiling was reached; this load cannot continue");
    return yaml_outcome{ std::nullopt, yaml_failure::exhausted };
}

yaml_outcome refused(log_sink &log, const source_location &at, const std::string &why)
{
    log.log(level::error, diagnostic_code::expression_error, at, why);
    return yaml_outcome{ std::nullopt, yaml_failure::refused };
}

yaml_outcome read_events(std::istream &in, value_builder &builder, log_sink &log,
                         const source_location &at)
{
    YAML::Parser reader(in);
    if(!reader.HandleNextDocument(builder))
        return yaml_outcome{ builder.result(), yaml_failure::none };
    if(reader)
        return refused(log, at, "the auxiliary document holds more than one document");
    return yaml_outcome{ builder.result(), yaml_failure::none };
}

// The parser drops a leading UTF-8 byte-order mark and converts UTF-16 or UTF-32 input, which it
// knows by its byte-order mark or a zero byte among the first four; its marks then count positions
// in the bytes handed on here only for UTF-8 input with the mark dropped.
std::string_view counted_bytes(std::string_view bytes)
{
    if(bytes.starts_with("\xFE\xFF") || bytes.starts_with("\xFF\xFE")
       || bytes.substr(0, 4).find('\0') != std::string_view::npos)
        return {};
    return bytes.starts_with("\xEF\xBB\xBF") ? bytes.substr(3) : bytes;
}

// The seam hands over bytes and never a path, so nothing here opens, resolves or names a file;
// the byte ceiling is charged before the parser is given anything to read.
yaml_outcome read_document(std::string_view bytes, const evaluator_limits &limits,
                           evaluator_counters &counters, log_sink &log, const source_location &at)
{
    if(bytes.size() > limits.bytes - counters.bytes)
        return over_byte_ceiling(log, at);
    counters.bytes += bytes.size();
    const std::string_view counted = counted_bytes(bytes);
    std::istringstream in{ std::string(counted.empty() ? bytes : counted) };
    value_builder builder(limits, counters, log, at, counted);
    return read_events(in, builder, log, at);
}

// Nothing raised beneath this call may leave it: the module's contract is a returned outcome and
// the third-party parser drives the walk. The stop type derives from nothing and keeps the first
// handler, which is what keeps the catch-all off it.
yaml_outcome contained_parse(std::string_view bytes, const evaluator_limits &limits,
                             evaluator_counters &counters, log_sink &log, const source_location &at)
{
    try
    {
        return read_document(bytes, limits, counters, log, at);
    }
    catch(const parse_stopped &stop)
    {
        return yaml_outcome{ std::nullopt, stop.why };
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

yaml_outcome yaml_document_reader::parse(std::string_view bytes, const evaluator_limits &limits,
                                         evaluator_counters &counters, log_sink &log,
                                         const source_location &at) const
{
    contained_sink guarded(log);
    return contained_parse(bytes, limits, counters, guarded, at);
}

}
