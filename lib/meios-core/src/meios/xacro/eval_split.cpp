#include "eval_split.h"
#include "eval_parser.h"
#include "python_space.h"
#include "eval_numeric_ops.h"
#include "eval_call_arguments.h"

#include "meios/xacro/value.h"
#include "meios/xacro/value_render.h"

#include "meios/detail/utf8.h"
#include "meios/detail/article.h"

#include <limits>
#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <optional>
#include <string_view>

namespace meios::detail
{
namespace
{

constexpr std::string_view parameters[] = {"sep", "maxsplit"};

constexpr std::uint64_t unlimited = std::numeric_limits<std::uint64_t>::max();

bool push_field(parser &p, std::vector<value> &fields, std::string_view text)
{
    if(!admits_element(p))
        return false;
    fields.push_back(text_result(p, std::string(text)));
    return p.ok;
}

value split_result(parser &p, std::vector<value> fields)
{
    p.exercised(evaluator_construct::named_split);
    return value::make_sequence(std::move(fields));
}

// The separator form splits on every occurrence until the count is spent and keeps the field
// between two adjacent separators and at either end.
value split_text(parser &p, std::string_view text, std::string_view separator, std::uint64_t count)
{
    std::vector<value> fields;
    std::size_t at = 0;
    for(std::size_t found = text.find(separator); found != std::string_view::npos && count > 0;
        found = text.find(separator, at), --count)
    {
        if(!push_field(p, fields, text.substr(at, found - at)))
            return value{};
        at = found + separator.size();
    }
    if(!push_field(p, fields, text.substr(at)))
        return value{};
    return split_result(p, std::move(fields));
}

std::size_t past_space(std::string_view text, std::size_t at)
{
    while(const std::size_t width = python_space_at(text, at))
        at += width;
    return at;
}

std::size_t word_end(std::string_view text, std::size_t at)
{
    while(at < text.size() && python_space_at(text, at) == 0)
        at += decode_utf8(text, at).length;
    return at;
}

// CPython's split_whitespace (Objects/stringlib/split.h): runs of str.isspace() characters
// separate the fields and none is kept at either end; once the count is spent, the text after the
// next run is one last field, its trailing whitespace kept.
value split_space(parser &p, std::string_view text, std::uint64_t count)
{
    std::vector<value> fields;
    std::size_t at = past_space(text, 0);
    for(; at < text.size() && count > 0; --count)
    {
        const std::size_t end = word_end(text, at);
        if(!push_field(p, fields, text.substr(at, end - at)))
            return value{};
        at = past_space(text, end);
    }
    if(at < text.size() && !push_field(p, fields, text.substr(at)))
        return value{};
    return split_result(p, std::move(fields));
}

value split_bound(parser &p, const std::string &text, const bound_arguments &bound)
{
    const std::optional<std::uint64_t> count = match_count(p, bound[1], "split");
    if(!count)
        return value{};
    if(!bound[0] || bound[0]->kind() == value_kind::null)
        return split_space(p, text, *count);
    const std::optional<std::string> separator = bound[0]->text();
    if(!separator)
        return p.fail("the separator must be text or None, not " + with_article(kind_name(bound[0]->kind())));
    if(separator->empty())
        return p.fail("an empty separator does not split a string");
    return split_text(p, text, *separator, *count);
}

}

std::optional<std::uint64_t> match_count(parser &p, const std::optional<value> &given, std::string_view member)
{
    if(!given)
        return unlimited;
    if(const std::optional<bool> flag = given->boolean())
        return *flag ? 1 : 0;
    if(const std::optional<std::int64_t> number = given->integer())
        return *number < 0 ? unlimited : static_cast<std::uint64_t>(*number);
    const std::string spelling(member);
    if(given->kind() == value_kind::wide_integer)
        p.fail("a " + spelling + " count past 64 bits does not bound a " + spelling);
    else
        p.fail("the " + spelling + " count must be an integer, not " + with_article(kind_name(given->kind())));
    return std::nullopt;
}

value parse_split(parser &p, const value &given)
{
    const std::optional<call_arguments> arguments = read_call_arguments(p, "split");
    if(!arguments)
        return value{};
    const std::optional<bound_arguments> bound = bound_parameters(p, *arguments, parameters, "split");
    if(!bound)
        return value{};
    return split_bound(p, *given.text(), *bound);
}

}
