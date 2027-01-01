#ifndef HPP_GUARD_MEIOS_UNIT_EXPRESSION_CAUSES_H
#define HPP_GUARD_MEIOS_UNIT_EXPRESSION_CAUSES_H

#include <meios/diagnostic/diagnostic_code.h>

#include <meios/xacro/eval_failure_kind.h>

#include <string>
#include <vector>
#include <cstddef>
#include <iterator>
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
// A stem with several rows is one upstream text for refusals this side tells apart; each row is its own cause.
inline constexpr expression_cause expression_causes[]{
        {"list index out of range", meios::eval_failure_kind::error, meios::diagnostic_code::undefined_property, "is outside the sequence"},
        {"list indices must be integers", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "a sequence index must be an integer"},
        {"list indices must be integers", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "expected ']' after a subscript key"},
        {"slice indices must be integers or None", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "a slice bound must be an integer or None"},
        {"slice step cannot be zero", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "the step of a slice is zero"},
        {"slice(None, 1, None)", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "a mapping cannot be sliced"},
        {"'NoneType' object is not subscriptable", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "a null cannot be sliced"},
        {"invalid syntax", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "unexpected ':'"},
        {"invalid syntax", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "unexpected 'for'"},
        {"invalid syntax", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "unexpected ']'"},
        {"invalid syntax", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "unexpected ','"},
        {"invalid syntax", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "unexpected 'else'"},
        {"invalid syntax", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "unexpected '&'"},
        {"invalid syntax", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "unexpected '~'"},
        {"negative shift count", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "negative shift count"},
        {"unsupported operand type(s) for", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "takes integers, not"},
        {"bad operand type for unary ~", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "takes an integer, not"},
        {"'in' expected after for-loop variables", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "unexpected 'for'"},
        {"cannot assign to literal", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "unexpected 'for'"},
        {"expected 'else' after 'if' expression", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "unexpected 'for'"},
        {"'int' object is not callable", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "is bound to a value here, which is not a function to call"},
        {"'", meios::eval_failure_kind::error, meios::diagnostic_code::undefined_property, "is not present"},
        {"'", meios::eval_failure_kind::error, meios::diagnostic_code::undefined_property, "the mapping operand has no key"},
        {"keyword argument repeated", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "a keyword argument is repeated"},
        {"expected argument value expression", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "unexpected ')'"},
        {"can only concatenate str", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "concatenates only with another string"},
        {"can only concatenate list", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "concatenates only with another string"},
        {"can only concatenate list", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "a list joins only with another list"},
        {"unsupported operand type(s) for +:", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "concatenates only with another string"},
        {"unsupported operand type(s) for +:", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "a list joins only with another list"},
        {"unsupported operand type(s) for", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "a sequence operand has no arithmetic meaning here"},
        {"unsupported operand type(s) for", meios::eval_failure_kind::unsupported, meios::diagnostic_code::unsupported_expression, "has no arithmetic meaning here"},
        {"can't multiply sequence by non-int", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "a string repeats only by an integer count"},
        {"can't multiply sequence by non-int", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "a list repeats only by an integer count"},
        {"cannot fit 'int' into an index-sized integer", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "a repetition count past 64 bits"},
        {"'<' not supported between instances of", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "ordering comparison against a string"},
        {"'>=' not supported between instances of", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "ordering comparison against a string"},
        {"'<' not supported between instances of", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "has no arithmetic meaning here"},
        {"'<' not supported between instances of", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "no order between a sequence and"},
        {"'<' not supported between instances of", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "no order between two mappings"},
        {"'>' not supported between instances of", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "no order between a sequence and"},
        {"'>=' not supported between instances of", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "no order between a real and a sequence"},
        {"not all arguments converted during string formatting", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error,
         "the format string has no conversion for its operand"},
        {"not all arguments converted during string formatting", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error,
         "converts fewer values than its argument list of"},
        {"not enough arguments for format string", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "more conversions than its one operand fills"},
        {"not enough arguments for format string", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "more conversions than its argument list of"},
        {"not enough arguments for format string", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "takes that key's value alone"},
        {"* wants int", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "a '*' width or precision takes an integer"},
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
        {"Python int too large to convert to C ssize_t", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "a format width or precision past 2147483647"},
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
        {"object of type '", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "len counts the characters of text or the elements of a collection"},
        {"object of type 'builtin_function_or_method' has no len()", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "names a function, which has no text form"},
        {"'builtin_function_or_method' object is not subscriptable", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "names a function, which has no text form"},
        {"len() takes exactly one argument (0 given)", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "len needs an argument"},
        {"len() takes exactly one argument (2 given)", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "len takes at most 1 argument"},
        {"len() takes no keyword arguments", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "len takes its argument by position"},
        {"str() got an unexpected keyword argument", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "str has no parameter"},
        {"argument for str() given by name", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "twice, by position and by keyword"},
        {"str() argument 'encoding' must be str", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "str takes at most 1 argument"},
        {"'int' object is not iterable", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "list takes the characters of text or the elements of a collection"},
        {"'int' object is not iterable", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "a comprehension runs over the characters of text or the elements of a collection"},
        {"'float' object is not iterable", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "list takes the characters of text or the elements of a collection"},
        {"'float' object is not iterable", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "a comprehension runs over the characters of text or the elements of a collection"},
        {"'NoneType' object is not iterable", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "list takes the characters of text or the elements of a collection"},
        {"'NoneType' object is not iterable", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "a comprehension runs over the characters of text or the elements of a collection"},
        {"list expected at most 1 argument", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "list takes at most 1 argument"},
        {"list() takes no keyword arguments", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "list takes its argument by position"},
        {"str.lower() takes no", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "lower takes no argument"},
        {"Python int too large to convert to C ssize_t", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "a replace count past 64 bits"},
        {"replace() takes at least 2 positional arguments", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "the text to find and the text to put there, both by position"},
        {"replace() argument ", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "replace takes text in place of text"},
        {"'NoneType' object cannot be interpreted as an integer", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "the replace count must be an integer"},
        {"'float' object cannot be interpreted as an integer", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "the replace count must be an integer"},
        {"'str' object cannot be interpreted as an integer", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "the replace count must be an integer"},
        {"replace() takes at most 3 arguments", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "replace takes at most 3 arguments"},
        {"replace() takes at most 3 arguments", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "twice, by position and by keyword"},
        {"replace() got an unexpected keyword argument", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "replace has no parameter"},
        {"'dict_keys' object is not subscriptable", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "the result of keys() cannot be subscripted here"},
        {"'dict_keys' object is not subscriptable", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "the result of keys() cannot be sliced"},
        {"unsupported operand type(s) for", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "the result of keys() is not a list to repeat"},
        {"bad operand type for unary -", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "the result of keys() operand has no arithmetic meaning here"},
        {"'<' not supported between instances of", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "no order between the result of keys() and"},
        {"'dict_keys' object has no attribute", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "the result of keys() has no member"},
        {"not all arguments converted during string formatting", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "no conversion for the result of keys()"},
        {"cannot use 'list' as a dict key", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "a sequence is not a key here"},
        {"dict.keys() takes no", meios::eval_failure_kind::error, meios::diagnostic_code::expression_error, "keys() takes no argument"},
        {"The yaml dictionary has no key", meios::eval_failure_kind::error, meios::diagnostic_code::undefined_property, "is not present"},
};

inline std::size_t longest_stem(std::string_view recorded)
{
    std::size_t longest = 0;
    for(const expression_cause &row : expression_causes)
        if(recorded.starts_with(row.stem) && row.stem.size() > longest)
            longest = row.stem.size();
    return longest;
}

inline bool names_cause(const expression_cause &row, meios::eval_failure_kind kind, const std::vector<meios::diagnostic_code> &codes, const std::vector<std::string> &messages)
{
    if(kind != row.kind || codes.size() != 1 || codes.front() != row.code)
        return false;
    for(const std::string &message : messages)
        if(message.find(row.naming) != std::string::npos)
            return true;
    return false;
}

inline std::optional<std::size_t> matched_cause(std::string_view recorded, meios::eval_failure_kind kind, const std::vector<meios::diagnostic_code> &codes,
                                                const std::vector<std::string> &messages)
{
    const std::size_t longest = longest_stem(recorded);
    for(std::size_t at = 0; at < std::size(expression_causes); ++at)
    {
        const expression_cause &row = expression_causes[at];
        if(longest != 0 && row.stem.size() == longest && recorded.starts_with(row.stem) && names_cause(row, kind, codes, messages))
            return at;
    }
    return std::nullopt;
}

inline bool refuses_as_recorded(std::string_view recorded, meios::eval_failure_kind kind, const std::vector<meios::diagnostic_code> &codes, const std::vector<std::string> &messages)
{
    return matched_cause(recorded, kind, codes, messages).has_value();
}

}

#endif
