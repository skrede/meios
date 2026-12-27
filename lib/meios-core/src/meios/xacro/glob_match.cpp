#include "glob_match.h"
#include "glob_syntax.h"

#include <cstddef>
#include <optional>

namespace meios::detail
{

namespace
{

struct glob_cursor
{
    std::size_t pattern;
    std::size_t name;
};

char32_t fold(char32_t point, glob_case rule)
{
    const bool capital = point >= U'A' && point <= U'Z';
    return rule == glob_case::folded && capital ? point + (U'a' - U'A') : point;
}

bool in_class(std::string_view members, char32_t point, glob_case rule)
{
    for(std::size_t at = 0; at < members.size();)
    {
        const glob_span span = next_glob_span(members, at);
        if(fold(span.low, rule) <= point && point <= fold(span.high, rule))
            return true;
    }
    return false;
}

std::optional<std::size_t> token_match(std::string_view pattern, std::size_t at, char32_t point, glob_case rule)
{
    if(pattern[at] == '?')
        return at + 1;
    const std::optional<glob_class> found = pattern[at] == '[' ? read_glob_class(pattern, at + 1) : std::nullopt;
    if(found)
        return in_class(found->members, point, rule) != found->negated ? std::optional<std::size_t>{found->end} : std::nullopt;
    const utf8_point literal = glob_point(pattern, at);
    if(fold(literal.value, rule) == point)
        return at + literal.length;
    return std::nullopt;
}

bool step(std::string_view pattern, std::string_view name, glob_case rule, glob_cursor &at)
{
    if(at.pattern == pattern.size())
        return false;
    const utf8_point point                = glob_point(name, at.name);
    const std::optional<std::size_t> next = token_match(pattern, at.pattern, fold(point.value, rule), rule);
    if(next)
        at = glob_cursor{*next, at.name + point.length};
    return next.has_value();
}

}

glob_case host_glob_case()
{
#if defined(_WIN32)
    return glob_case::folded;
#else
    return glob_case::exact;
#endif
}

bool has_glob_magic(std::string_view text)
{
    return text.find_first_of("*?[") != std::string_view::npos;
}

// The greedy wildcard match: on a mismatch only the last star is retried, one code point further on,
// which suffices because a star matches any run; the match never recurses.
bool glob_match(std::string_view pattern, std::string_view name, glob_case rule)
{
    glob_cursor at{0, 0};
    std::optional<glob_cursor> star;
    while(at.name < name.size())
    {
        if(at.pattern < pattern.size() && pattern[at.pattern] == '*')
            star = glob_cursor{++at.pattern, at.name};
        else if(!step(pattern, name, rule, at))
        {
            if(!star)
                return false;
            star->name += glob_point(name, star->name).length;
            at = *star;
        }
    }
    return pattern.find_first_not_of('*', at.pattern) == std::string_view::npos;
}

}
