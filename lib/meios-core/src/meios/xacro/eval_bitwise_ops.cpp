#include "lexer.h"
#include "big_integer.h"
#include "eval_parser.h"
#include "eval_keys_view.h"
#include "eval_numeric_ops.h"

#include "meios/xacro/value.h"

#include "meios/xacro/detail/wide_integer.h"

#include <string>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

namespace meios::detail
{
namespace
{

std::string_view spelling_of(token_kind op)
{
    switch(op)
    {
        case token_kind::shift_left:  return "<<";
        case token_kind::shift_right: return ">>";
        case token_kind::ampersand:   return "&";
        case token_kind::caret:       return "^";
        default:                      return "|";
    }
}

value refuse_operand(parser &p, token_kind op, const value &v)
{
    return p.fail("the '" + std::string(spelling_of(op)) + "' operator takes integers, not " + named_kind(v));
}

bool negative(const value &v)
{
    const std::optional<wide_integer> wide = v.wide();
    return wide ? wide->negative() : *as_int(v) < 0;
}

template <typename Integer>
Integer combined(token_kind op, const Integer &a, const Integer &b)
{
    if(op == token_kind::ampersand)
        return a & b;
    return op == token_kind::caret ? a ^ b : a | b;
}

std::optional<std::int64_t> narrow_left(std::int64_t number, std::int64_t count)
{
    if(count >= 64)
        return std::nullopt;
    const auto shifted = static_cast<std::int64_t>(static_cast<std::uint64_t>(number) << count);
    return shifted >> count == number ? std::optional<std::int64_t>(shifted) : std::nullopt;
}

value left_shift(parser &p, const value &a, const value &b)
{
    const std::optional<std::int64_t> x = as_int(a), count = as_int(b);
    if(x && *x == 0)
        return value{ std::int64_t{ 0 } };
    if(x && count)
        if(const std::optional<std::int64_t> made = narrow_left(*x, *count))
            return value{ *made };
    if(!admits_digits(p, a))
        return value{};
    const big_integer number = big_integer_of(a);
    if(!count || static_cast<std::uint64_t>(*count) + number.bit_length() > widest_bits)
        return refuse_digits(p, "left shift", "would produce");
    return integer_result(p, number << static_cast<std::size_t>(*count), "left shift");
}

value right_shift(parser &p, const value &a, const value &b)
{
    const value emptied{ std::int64_t{ negative(a) ? -1 : 0 } };
    const std::optional<std::int64_t> x = as_int(a), count = as_int(b);
    if(!count)
        return emptied;
    if(x)
        return *count < 64 ? value{ *x >> *count } : emptied;
    if(!admits_digits(p, a))
        return value{};
    const big_integer number = big_integer_of(a);
    if(static_cast<std::uint64_t>(*count) >= number.bit_length())
        return emptied;
    const big_integer divisor = big_integer{ std::int64_t{ 1 } } << static_cast<std::size_t>(*count);
    return integer_result(p, floor_divmod(number, divisor).first, "right shift");
}

}

value shift(parser &p, const value &a, const value &b, token_kind op)
{
    if(!is_integral(a) || !is_integral(b))
        return refuse_operand(p, op, is_integral(a) ? b : a);
    if(negative(b))
        return p.fail("negative shift count under '" + std::string(spelling_of(op)) + "'");
    return op == token_kind::shift_left ? left_shift(p, a, b) : right_shift(p, a, b);
}

value bitwise(parser &p, const value &a, const value &b, token_kind op)
{
    if(a.is_keys_view() || b.is_keys_view())
        return refuse_view_operator(p, a, b, spelling_of(op));
    if(op == token_kind::pipe && a.kind() == value_kind::mapping && b.kind() == value_kind::mapping)
        return p.fail_unsupported("'|' of two mappings is not read by the built-in evaluator — use eval-python");
    if(!is_integral(a) || !is_integral(b))
        return refuse_operand(p, op, is_integral(a) ? b : a);
    const std::optional<std::int64_t> x = as_int(a), y = as_int(b);
    if(a.boolean() && b.boolean())
        return value{ combined(op, *x, *y) != 0 };
    if(x && y)
        return value{ combined(op, *x, *y) };
    if(!admits_digits(p, a) || !admits_digits(p, b))
        return value{};
    return integer_result(p, combined(op, big_integer_of(a), big_integer_of(b)), "bitwise operation");
}

value complement(parser &p, const value &v)
{
    if(!is_integral(v))
        return p.fail("the '~' operator takes an integer, not " + named_kind(v));
    if(const std::optional<std::int64_t> x = as_int(v))
        return value{ ~*x };
    if(!admits_digits(p, v))
        return value{};
    return integer_result(p, -big_integer_of(v) - big_integer{ std::int64_t{ 1 } }, "complement");
}

}
