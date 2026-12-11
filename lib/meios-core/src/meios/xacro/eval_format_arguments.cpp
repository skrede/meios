#include "lexer.h"
#include "eval_format.h"
#include "eval_parser.h"
#include "eval_numeric_ops.h"
#include "eval_format_arguments.h"

#include "meios/xacro/value.h"

#include <span>
#include <string>
#include <vector>
#include <cstddef>
#include <optional>

namespace meios::detail
{

namespace
{

bool opens_argument_list(const parser &p)
{
    if(!p.at(token_kind::lparen))
        return false;
    const std::size_t inside = p.pos + 1;
    return p.tokens[inside].kind == token_kind::rparen || p.tokens[p.spans.group_end(inside)].kind == token_kind::comma;
}

bool takes_postfix(const parser &p)
{
    return p.at(token_kind::lbracket) || p.at(token_kind::dot) || p.at(token_kind::lparen);
}

std::optional<std::vector<value>> parse_argument_list(parser &p)
{
    ++p.pos;
    std::vector<value> values;
    while(p.ok && !p.at(token_kind::rparen))
    {
        if(!admits_element(p))
            return std::nullopt;
        values.push_back(parse_ternary(p));
        if(!p.accept(token_kind::comma))
            break;
    }
    if(p.ok && !p.accept(token_kind::rparen))
        p.fail("expected ')' after the argument list of '%'");
    else if(p.ok && takes_postfix(p))
        p.fail_unsupported("a parenthesized list of values takes no subscript, member or call in the built-in evaluator — use eval-python");
    if(!p.ok)
        return std::nullopt;
    return values;
}

value close_parenthesized(parser &p, value inner)
{
    if(p.ok && p.at(token_kind::comma))
        return p.fail_unsupported("a parenthesized list of values is a tuple, which the built-in evaluator reads only as the list a string's '%' formats against — use eval-python");
    if(!p.accept(token_kind::rparen))
        return p.fail("expected ')'");
    return inner;
}

}

value parse_percent_operand(parser &p, const value &left)
{
    const std::optional<std::string> format = left.text();
    if(!p.ok || !format || !opens_argument_list(p))
        return modulo(p, left, parse_unary(p));
    const std::optional<std::vector<value>> listed = parse_argument_list(p);
    if(!listed)
        return value{};
    return format_text(p, *format, std::span<const value>(*listed));
}

value parse_parenthesized(parser &p)
{
    p.accept(token_kind::lparen);
    return close_parenthesized(p, parse_ternary(p));
}

}
