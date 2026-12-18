#include "lexer.h"
#include "big_integer.h"
#include "eval_parser.h"
#include "eval_builtins.h"
#include "numeric_order.h"
#include "eval_constants.h"
#include "eval_keys_view.h"
#include "numeric_detail.h"
#include "reference_names.h"
#include "eval_math_result.h"
#include "eval_numeric_ops.h"
#include "eval_loop_binding.h"
#include "eval_timestamp_use.h"
#include "eval_truth_operand.h"
#include "eval_xacro_helpers.h"

#include "meios/xacro/value.h"

#include "meios/xacro/detail/text_form.h"
#include "meios/xacro/detail/scope_read.h"

#include "meios/detail/utf8.h"

#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/diagnostic_code.h"

#include <cmath>
#include <string>
#include <vector>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

namespace meios::detail
{
namespace
{

value math_abs(parser &p, const value &v)
{
    if(v.kind() == value_kind::real)
        return real_result(p, std::fabs(*v.real()));
    if(is_integral(v))
        return integer_abs(p, v);
    return value{ need_int(p, v) };
}

// Past 64 bits a whole real is read as the exact integer it holds, at most 309 digits.
value rounded_integer(parser &p, const value &v, math_fn rounding)
{
    if(is_integral(v))
        return v.kind() == value_kind::boolean ? value{ *as_int(v) } : v;
    const double number = need_double(p, v);
    if(!std::isfinite(number)) return p.fail("a number that is not finite has no integer to round to");
    const double whole = rounding(number);
    if(const std::optional<std::int64_t> narrow = int_from_double(whole))
        return value{ *narrow };
    return integer_result(p, *big_integer::from_spelling(integral_digits(whole)), "rounding");
}

// Python reads an only argument as the elements to reduce, where a one-character string is its own only element.
bool reduces_elements(const value &only)
{
    const std::optional<std::string> text = only.text();
    if(text)
        return text->empty() || decode_utf8(*text, 0).length != text->size();
    return only.kind() == value_kind::sequence || only.kind() == value_kind::mapping;
}

value refuse_elements(parser &p, std::string_view name, const value &only)
{
    return p.fail_unsupported(std::string(name) + "() over the elements of " + named_kind(only)
                              + " is not read by the built-in evaluator — use eval-python");
}

// The first of equal arguments is the answer, so an argument replaces it only when strictly
// greater for max or strictly smaller for min.
value math_reduce(parser &p, std::string_view name, const std::vector<value> &args)
{
    if(args.empty()) return p.fail(std::string(name) + "() needs an argument");
    if(args.size() == 1 && reduces_elements(args[0])) return refuse_elements(p, name, args[0]);
    if(holds_timestamp(args)) return timestamp_extreme(p, name, args);
    const std::partial_ordering wanted = name == "max" ? std::partial_ordering::greater : std::partial_ordering::less;
    value best = args[0];
    for(std::size_t i = 1; i < args.size(); ++i)
    {
        const std::optional<std::partial_ordering> order = numeric_order(args[i], best);
        if(!order)
        {
            need_double(p, is_number(best) ? args[i] : best);
            return value{};
        }
        if(*order == wanted) best = args[i];
    }
    return best;
}

value call_unary(parser &p, std::string_view name, const value &arg)
{
    if(name == "abs")     return math_abs(p, arg);
    if(name == "floor")   return rounded_integer(p, arg, [](double x) { return std::floor(x); });
    if(name == "ceil")    return rounded_integer(p, arg, [](double x) { return std::ceil(x); });
    if(name == "radians") return real_result(p, need_double(p, arg) * (3.141592653589793 / 180.0));
    if(name == "degrees") return real_result(p, need_double(p, arg) * (180.0 / 3.141592653589793));
    const math_fn fn = unary_math_fn(name);
    if(fn != nullptr) return math_result(p, fn, need_double(p, arg));
    if((name == "int" || name == "float") && arg.kind() == value_kind::timestamp) return refuse_timestamp_misuse(p, std::string(name) + "() of");
    return p.fail_unsupported("unsupported function '" + std::string(name) + "' — use eval-python");
}

bool is_constructor(std::string_view name)
{
    return name == "set" || name == "tuple";
}

value refuse_constructor(parser &p, std::string_view name)
{
    return p.fail_unsupported("the Python constructor '" + std::string(name) + "()' — use eval-python");
}

value parse_call(parser &p, std::string_view name)
{
    p.accept(token_kind::lparen);
    std::vector<value> args;
    if(!p.at(token_kind::rparen))
        do { args.push_back(parse_ternary(p)); } while(p.accept(token_kind::comma));
    if(!p.accept(token_kind::rparen)) return p.fail("expected ')' after arguments");
    const value result = call_math(p, name, args);
    if(p.ok && listed(mathematics_names, name))
        p.exercised(evaluator_construct::math_call);
    return result;
}

}

std::string not_defined(std::string_view name)
{
    return "nothing in scope binds '" + std::string(name) + "'";
}

std::string undefined_name(const eval_scope &scope, std::string_view name)
{
    std::string message = not_defined(name);
    if(scope.arguments().contains(name))
        message += " — '" + std::string(name) + "' is an argument; read it with $(arg " + std::string(name) + ")";
    return message;
}

value refuse_namespace_read(parser &p, std::string_view spelling)
{
    return p.fail(named_without_text(spelling, "an include namespace") + "; read one of its names as " + std::string(spelling) + ".<name>");
}

value call_name(parser &p, std::string_view name)
{
    if(name == "dict") return parse_dict(p);
    if(bare_helper_named(name)) return bare_helper_call(p, name);
    if(builtin_named(name)) return builtin_call(p, name);
    if(is_constructor(name)) return refuse_constructor(p, name);
    return parse_call(p, name);
}

value parse_name(parser &p)
{
    const level_guard level(p);
    if(!level.admitted()) return value{};
    std::string_view name = name_of(p.peek());
    ++p.pos;
    if(p.accept(token_kind::dot)) return parse_dotted(p, name);
    if(loop_binds(p, name)) return read_loop(p, name);
    if(p.at(token_kind::lparen)) return call_name(p, name);
    const name_read bound = read_name(p.scope, name, p.nesting);
    if(bound.failed()) return p.fail_reported(bound.failure);
    if(bound.space) return refuse_namespace_read(p, name);
    if(!bound.bound) return unbound_name(p, name);
    return read_named(p, name, *bound.bound);
}

value call_math(parser &p, std::string_view name, const std::vector<value> &args)
{
    if(name == "min" || name == "max") return math_reduce(p, name, args);
    if(name == "atan2" && args.size() == 2)
        return math_result(p, [](double y, double x) { return std::atan2(y, x); }, need_double(p, args[0]), need_double(p, args[1]));
    if(args.size() == 1) return call_unary(p, name, args[0]);
    return p.fail_unsupported("unsupported function '" + std::string(name) + "' — use eval-python");
}

value parse_not(parser &p)
{
    const level_guard level(p);
    if(!level.admitted()) return value{};
    if(!p.accept(token_kind::kw_not)) return parse_membership(p);
    if(const std::optional<bool> bare = truth_operand(p)) return value{ !*bare };
    return value{ !need_truth(p, parse_not(p)) };
}

}
