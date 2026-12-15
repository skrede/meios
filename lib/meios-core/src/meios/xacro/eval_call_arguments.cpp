#include "lexer.h"
#include "eval_parser.h"
#include "eval_call_arguments.h"

#include "meios/xacro/value.h"

#include "meios/xacro/detail/text_form.h"

#include <span>
#include <string>
#include <cstddef>
#include <utility>
#include <optional>
#include <algorithm>
#include <string_view>

namespace meios::detail
{
namespace
{

bool named(const call_arguments &arguments, std::string_view name)
{
    return std::ranges::any_of(arguments.keywords, [name](const auto &one) { return one.first == name; });
}

bool refused(parser &p, const std::string &message)
{
    p.fail(message);
    return false;
}

// Puts the name in place before its value is read, so that the frame the value is read under holds no string.
bool open_keyword(parser &p, call_arguments &arguments)
{
    std::string name(name_of(p.peek()));
    if(named(arguments, name))
        return refused(p, "the keyword argument '" + name + "' is given twice");
    p.pos += 2;
    arguments.keywords.emplace_back(std::move(name), value{});
    return true;
}

bool admits_positional(parser &p, const call_arguments &arguments)
{
    return arguments.keywords.empty() || refused(p, "a positional argument follows a keyword argument");
}

bool read_one(parser &p, call_arguments &arguments)
{
    const bool keyword = at_keyword(p);
    if(!(keyword ? open_keyword(p, arguments) : admits_positional(p, arguments)))
        return false;
    value &slot = keyword ? arguments.keywords.back().second : arguments.positional.emplace_back();
    slot = parse_ternary(p);
    return p.ok;
}

std::nullopt_t refuse_uncalled(parser &p, std::string_view spelling)
{
    return refused_call(p, named_without_text(spelling, "a function") + "; call it with its arguments");
}

std::nullopt_t refuse_unclosed(parser &p)
{
    return refused_call(p, "expected ')' after arguments");
}

std::optional<std::size_t> slot_of(std::span<const std::string_view> parameters, std::string_view name)
{
    const auto found = std::ranges::find(parameters, name);
    if(found == parameters.end())
        return std::nullopt;
    return static_cast<std::size_t>(found - parameters.begin());
}

}

std::nullopt_t refused_call(parser &p, const std::string &message)
{
    p.fail(message);
    return std::nullopt;
}

// A name is only a keyword argument when an assignment follows it; the token after a name is always readable, because
// the stream ends with a token of its own.
bool at_keyword(const parser &p)
{
    return p.at(token_kind::name) && p.tokens[p.pos + 1].kind == token_kind::assign;
}

std::optional<call_arguments> read_call_arguments(parser &p, std::string_view spelling)
{
    if(!p.accept(token_kind::lparen))
        return refuse_uncalled(p, spelling);
    call_arguments arguments;
    while(!p.at(token_kind::rparen))
    {
        if(!read_one(p, arguments))
            return std::nullopt;
        if(!p.accept(token_kind::comma))
            break;
    }
    if(!p.accept(token_kind::rparen))
        return refuse_unclosed(p);
    return arguments;
}

std::optional<value> keyword_value(const call_arguments &arguments, std::string_view name)
{
    const auto found = std::ranges::find(arguments.keywords, name, &std::pair<std::string, value>::first);
    if(found == arguments.keywords.end())
        return std::nullopt;
    return found->second;
}

std::optional<bound_arguments> bound_parameters(parser &p, const call_arguments &arguments, std::span<const std::string_view> parameters, std::string_view spelling)
{
    const std::string callee(spelling);
    if(arguments.positional.size() > parameters.size())
        return refused_call(p, callee + " takes at most " + std::to_string(parameters.size()) + (parameters.size() == 1 ? " argument" : " arguments"));
    bound_arguments slots(arguments.positional.begin(), arguments.positional.end());
    slots.resize(parameters.size());
    for(const auto &[name, given] : arguments.keywords)
    {
        const std::optional<std::size_t> slot = slot_of(parameters, name);
        if(!slot)
            return refused_call(p, callee + " has no parameter '" + name + "'");
        if(slots[*slot])
            return refused_call(p, callee + " receives '" + name + "' twice, by position and by keyword");
        slots[*slot] = given;
    }
    return slots;
}

}
