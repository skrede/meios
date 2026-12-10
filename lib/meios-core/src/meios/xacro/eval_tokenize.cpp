#include "eval_parser.h"
#include "eval_numeric_ops.h"
#include "eval_call_arguments.h"
#include "eval_xacro_messages.h"

#include "meios/xacro/value.h"
#include "meios/xacro/value_render.h"

#include "meios/detail/utf8.h"
#include "meios/detail/article.h"

#include <string>
#include <vector>
#include <cstddef>
#include <utility>
#include <optional>
#include <string_view>

namespace meios::detail
{
namespace
{

constexpr std::string_view parameters[] = {"s", "sep", "skip_empty"};

constexpr std::u32string_view default_separators = U",; ";

// xacro writes the separators into a regular-expression character class. The core reads them as literal characters
// only, so a character the class syntax gives a meaning of its own (an escape, a bracket, a leading caret, a dash
// between two characters) is left to eval-python.
bool class_syntax(std::u32string_view separators, std::size_t at)
{
    const char32_t one = separators[at];
    if(one == U'\\' || one == U'[' || one == U']')
        return true;
    if(one == U'^')
        return at == 0;
    return one == U'-' && at != 0 && at + 1 != separators.size();
}

std::optional<std::u32string> decoded(std::string_view spelled)
{
    std::u32string points;
    for(std::size_t at = 0; at < spelled.size();)
    {
        const utf8_point point = decode_utf8(spelled, at);
        if(point.value == malformed_utf8)
            return std::nullopt;
        points += point.value;
        at += point.length;
    }
    return points;
}

std::nullopt_t left_to_python(parser &p, const std::string &message)
{
    p.fail_unsupported(message + " — use eval-python");
    return std::nullopt;
}

std::optional<std::u32string> separator_set(parser &p, const std::optional<value> &given)
{
    if(!given)
        return std::u32string(default_separators);
    const std::optional<std::string> spelled = render_scalar(*given);
    if(!spelled)
        return left_to_python(p, "a separator set spelled by " + with_article(kind_name(given->kind())));
    const std::optional<std::u32string> separators = decoded(*spelled);
    if(!separators)
        return refused_call(p, "the separator set is not well-formed text");
    if(separators->empty())
        return refused_call(p, "an empty separator set does not split a string");
    for(std::size_t at = 0; at < separators->size(); ++at)
        if(class_syntax(*separators, at))
            return left_to_python(p, "the separator set '" + *spelled + "' holds a character a pattern class reads as syntax");
    return separators;
}

bool kept(parser &p, std::vector<value> &fields, std::string_view field, bool skip_empty)
{
    if(field.empty() && skip_empty)
        return true;
    if(!admits_element(p))
        return false;
    fields.push_back(text_result(p, std::string(field)));
    return p.ok;
}

value split_fields(parser &p, std::string_view text, std::u32string_view separators, bool skip_empty)
{
    std::vector<value> fields;
    std::size_t start = 0;
    for(std::size_t at = 0; at < text.size();)
    {
        const utf8_point point = decode_utf8(text, at);
        at += point.length;
        if(separators.find(point.value) == std::u32string_view::npos)
            continue;
        if(!kept(p, fields, text.substr(start, at - point.length - start), skip_empty))
            return value{};
        start = at;
    }
    if(!kept(p, fields, text.substr(start), skip_empty))
        return value{};
    return value::make_sequence(std::move(fields));
}

value split_bound(parser &p, const bound_arguments &bound, std::string_view spelling)
{
    if(!bound[0])
        return p.fail(std::string(spelling) + " needs the text to split");
    const std::optional<std::string> text = bound[0]->text();
    if(!text)
        return p.fail(std::string(spelling) + " splits text, not " + with_article(kind_name(bound[0]->kind())));
    const std::optional<std::u32string> separators = separator_set(p, bound[1]);
    if(!separators)
        return value{};
    const std::optional<bool> skip_empty = bound[2] ? truthy(*bound[2]) : std::optional<bool>(true);
    if(!skip_empty)
        return p.fail("whether to drop empty fields is read as a truth value, which this value does not have");
    return split_fields(p, *text, *separators, *skip_empty);
}

}

value tokenized_text(parser &p, std::string_view spelling)
{
    const std::optional<call_arguments> arguments = read_call_arguments(p, spelling);
    if(!arguments)
        return value{};
    const std::optional<bound_arguments> bound = bound_parameters(p, *arguments, parameters, spelling);
    if(!bound)
        return value{};
    return split_bound(p, *bound, spelling);
}

}
