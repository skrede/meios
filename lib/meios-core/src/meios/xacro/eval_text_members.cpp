#include "eval_split.h"
#include "eval_parser.h"
#include "eval_session.h"
#include "eval_keys_view.h"
#include "weighted_level.h"
#include "eval_numeric_ops.h"
#include "eval_text_members.h"
#include "eval_call_arguments.h"

#include "meios/xacro/value.h"

#include "meios/detail/utf8.h"

#include <limits>
#include <string>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <optional>
#include <string_view>

namespace meios::detail
{
namespace
{

constexpr std::string_view replace_parameters[] = {"old", "new", "count"};

struct replacement
{
    std::string_view text;
    std::string_view pattern;
    std::string_view with;
};

// An empty pattern matches at every character boundary, the end of the text included, and nothing starts past the end.
std::size_t past_match(const replacement &one, std::size_t at)
{
    if(!one.pattern.empty())
        return at + one.pattern.size();
    return at + (at < one.text.size() ? decode_utf8(one.text, at).length : 1);
}

std::uint64_t matches(const replacement &one, std::uint64_t most)
{
    std::uint64_t found = 0;
    for(std::size_t at = one.text.find(one.pattern); at != std::string_view::npos && found < most; at = one.text.find(one.pattern, past_match(one, at)))
        ++found;
    return found;
}

// A search may compare the whole pattern at every place it can start.
bool admits_search(parser &p, const replacement &one)
{
    const std::uint64_t pattern = one.pattern.size();
    const std::uint64_t starts  = one.text.size() < pattern ? 0 : one.text.size() - pattern + 1;
    return admits_reading_of(p, one.text.size() + starts * pattern);
}

bool admits_result(parser &p, const replacement &one, std::uint64_t times)
{
    const std::size_t kept = one.text.size() - static_cast<std::size_t>(times) * one.pattern.size();
    const bool fits        = one.with.empty() || times <= (std::numeric_limits<std::size_t>::max() - kept) / one.with.size();
    if(!fits)
        latch_exhausted(p.session, "string length", p.log, p.anchor);
    else if(p.session.admits_string_length(kept + static_cast<std::size_t>(times) * one.with.size(), p.log, p.anchor))
        return true;
    return p.refuse_exhausted();
}

std::string substituted(const replacement &one, std::uint64_t times)
{
    std::string out;
    std::size_t copied = 0;
    std::size_t from   = 0;
    for(; times > 0; --times)
    {
        const std::size_t at = one.text.find(one.pattern, from);
        out += one.text.substr(copied, at - copied);
        out += one.with;
        copied = at + one.pattern.size();
        from   = past_match(one, at);
    }
    out += one.text.substr(copied);
    return out;
}

value replaced(parser &p, const replacement &one, std::uint64_t most)
{
    if(!admits_search(p, one))
        return value{};
    const std::uint64_t times = matches(one, most);
    if(!admits_result(p, one, times))
        return value{};
    return text_result(p, substituted(one, times));
}

value replace_bound(parser &p, const std::string &text, const bound_arguments &bound)
{
    const std::optional<std::string> pattern = bound[0]->text();
    const std::optional<std::string> with    = bound[1]->text();
    if(!pattern || !with)
        return p.fail("replace takes text in place of text, not " + named_kind(*(pattern ? bound[1] : bound[0])));
    const std::optional<std::uint64_t> most = match_count(p, bound[2], "replace");
    if(!most)
        return value{};
    return replaced(p, replacement{text, *pattern, *with}, *most);
}

value replace_given(parser &p, const value &text, const std::optional<call_arguments> &given)
{
    if(!given)
        return value{};
    if(given->positional.size() < 2)
        return p.fail("replace takes the text to find and the text to put there, both by position");
    const std::optional<bound_arguments> bound = bound_parameters(p, *given, replace_parameters, "replace");
    return bound ? replace_bound(p, *text.text(), *bound) : value{};
}

}

value parse_lower(parser &p, const value &given)
{
    p.accept(token_kind::lparen);
    if(!p.accept(token_kind::rparen))
        return p.fail("lower takes no argument");
    std::string lowered = *given.text();
    for(char &one : lowered)
    {
        if(static_cast<unsigned char>(one) >= 0x80)
            return p.fail_unsupported("lower of a string holding a non-ASCII character is not read by the built-in evaluator — use eval-python");
        if(one >= 'A' && one <= 'Z')
            one = static_cast<char>(one - 'A' + 'a');
    }
    return text_result(p, std::move(lowered));
}

value parse_replace(parser &p, const value &given)
{
    const weighted_level_guard levels(p, call_level_cost);
    if(!levels.admitted())
        return value{};
    return replace_given(p, given, read_call_arguments(p, "replace"));
}

}
