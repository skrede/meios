#ifndef HPP_GUARD_MEIOS_UNIT_EXPRESSION_CAUSES_H
#define HPP_GUARD_MEIOS_UNIT_EXPRESSION_CAUSES_H

#include <meios/diagnostic/diagnostic_code.h>

#include <meios/xacro/eval_failure_kind.h>

#include <string>
#include <vector>
#include <optional>
#include <string_view>

namespace oracle
{

struct expression_cause
{
    std::string_view stem;
    meios::eval_failure_kind kind;
    meios::diagnostic_code code;
    std::string_view naming;
};

// Upstream's recorded line is classified as tests/refusal_causes.h classifies a document's, and this side is held to its own failure for that cause.
inline constexpr expression_cause expression_causes[]{
        {"list index out of range", meios::eval_failure_kind::error, meios::diagnostic_code::undefined_property, "is outside the sequence"},
        {"list indices must be integers", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "a sequence index must be an integer"},
        {"'", meios::eval_failure_kind::error, meios::diagnostic_code::undefined_property, "is not present"},
        {"keyword argument repeated", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "a keyword argument is repeated"},
        {"expected argument value expression", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "unexpected ')'"},
        {"can only concatenate str", meios::eval_failure_kind::unsupported, meios::diagnostic_code::unsupported_expression, "concatenates only with another string"},
        {"unsupported operand type(s) for +:", meios::eval_failure_kind::unsupported, meios::diagnostic_code::unsupported_expression, "concatenates only with another string"},
        {"unsupported operand type(s) for", meios::eval_failure_kind::unsupported, meios::diagnostic_code::unsupported_expression, "has no arithmetic meaning here"},
        {"can't multiply sequence by non-int", meios::eval_failure_kind::unsupported, meios::diagnostic_code::unsupported_expression, "a string repeats only by an integer count"},
        {"cannot fit 'int' into an index-sized integer", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "a repetition count past 64 bits"},
        {"'<' not supported between instances of", meios::eval_failure_kind::unsupported, meios::diagnostic_code::unsupported_expression, "ordering comparison against a string"},
        {"'>=' not supported between instances of", meios::eval_failure_kind::unsupported, meios::diagnostic_code::unsupported_expression, "ordering comparison against a string"},
        {"not all arguments converted during string formatting", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error,
         "the format string has no conversion for its operand"},
        {"not enough arguments for format string", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "more conversions than its one operand fills"},
        {"incomplete format", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "the format string ends inside a conversion"},
        {"unsupported format character", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "is not a format conversion"},
        {"format requires a mapping", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "a conversion naming a key needs a mapping operand"},
        {"precision too big", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "does not size a field"},
        {"must be real number, not", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "conversion formats a number, not"},
        {"int too large to convert to float", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "is too large for a real"},
        {"%d format: a real number is required", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "conversion formats a number, not"},
        {"%x format: an integer is required", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "conversion formats an integer, not"},
        {"%o format: an integer is required", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "conversion formats an integer, not"},
        {"%c requires an int or a unicode character, not a string of length", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error,
         "takes a string of one character"},
        {"%c requires an int or a unicode character, not", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "takes an integer or a one-character string"},
        {"%c arg not in range", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "takes a code point from 0 to 1114111"},
        {"'in <string>' requires string as left operand", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "only a string is contained in a string"},
        {"empty separator", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "an empty separator does not split"},
        {"must be str or None", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "the separator must be text"},
        {"'float' object cannot be interpreted as an integer", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "the split count must be an integer"},
        {"'str' object cannot be interpreted as an integer", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "the split count must be an integer"},
        {"'NoneType' object cannot be interpreted as an integer", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "the split count must be an integer"},
        {"Python int too large to convert to C ssize_t", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "a split count past 64 bits"},
        {"split() got an unexpected keyword argument", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "split has no parameter"},
        {"split() takes at most 2 arguments", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "split takes at most 2 arguments"},
        {"argument for split() given by name", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "twice, by position and by keyword"},
        {"division by zero", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "the divisor of '/' is zero"},
        {"(34, 'Numerical result out of range')", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "is not a finite number"},
        {"zero to a negative power", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "is not a finite number"},
        {"expected a finite input", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "is not a finite number"},
        {"expected a nonnegative input", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "is not a finite number"},
        {"expected a number in range from -1 up to 1", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "is not a finite number"},
        {"cannot convert float", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "has no integer to round to"},
        {"The yaml dictionary has no key", meios::eval_failure_kind::error, meios::diagnostic_code::undefined_property, "is not present"},
};

inline std::optional<expression_cause> cause_of(std::string_view recorded)
{
    std::optional<expression_cause> best;
    for(const expression_cause &row : expression_causes)
    {
        if(recorded.starts_with(row.stem) && (!best || row.stem.size() > best->stem.size()))
            best = row;
    }
    return best;
}

inline bool refuses_as_recorded(std::string_view recorded, meios::eval_failure_kind kind, const std::vector<meios::diagnostic_code> &codes, const std::vector<std::string> &messages)
{
    const std::optional<expression_cause> cause = cause_of(recorded);
    if(!cause || kind != cause->kind || codes.size() != 1 || codes.front() != cause->code)
        return false;
    for(const std::string &message : messages)
        if(message.find(cause->naming) != std::string::npos)
            return true;
    return false;
}

}

#endif
