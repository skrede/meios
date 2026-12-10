#include "eval_parser.h"
#include "eval_constants.h"
#include "reference_names.h"
#include "eval_numeric_ops.h"

#include "meios/xacro/value.h"

#include "meios/xacro/detail/text_form.h"

#include "meios/diagnostic/diagnostic_code.h"

#include <span>
#include <cmath>
#include <string>
#include <optional>
#include <string_view>

namespace meios::detail
{
namespace
{

std::optional<double> constant_named(std::string_view name)
{
    for(const global_constant &one : global_constants)
        if(one.name == name)
            return one.number;
    return std::nullopt;
}

std::span<const std::string_view> head_names(std::string_view head)
{
    if(head == "math")
        return mathematics_names;
    return python_namespace_names;
}

bool core_calls(std::string_view name)
{
    return listed(core_functions, name) || name == "dict";
}

std::string uncalled_function(std::string_view spelling)
{
    return named_without_text(spelling, "a function") + "; call it with its arguments";
}

value unbound_global(parser &p, std::string_view name, const std::string &undefined)
{
    if(const std::optional<double> constant = constant_named(name))
        return real_result(p, *constant);
    if(listed(global_namespaces, name))
        return p.fail(named_without_text(name, "a namespace") + "; read one of its names as " + std::string(name) + ".<name>");
    if(listed(root_symbols, name))
        return p.fail(uncalled_function(name));
    return p.fail(undefined, diagnostic_code::undefined_property);
}

}

math_fn unary_math_fn(std::string_view name)
{
    if(name == "sin")  return [](double x) { return std::sin(x); };
    if(name == "cos")  return [](double x) { return std::cos(x); };
    if(name == "tan")  return [](double x) { return std::tan(x); };
    if(name == "asin") return [](double x) { return std::asin(x); };
    if(name == "acos") return [](double x) { return std::acos(x); };
    if(name == "atan") return [](double x) { return std::atan(x); };
    if(name == "sqrt") return [](double x) { return std::sqrt(x); };
    return nullptr;
}

value unbound_name(parser &p, std::string_view name)
{
    return unbound_global(p, name, undefined_name(p.scope, name));
}

value unbound_member(parser &p, std::string_view name)
{
    return unbound_global(p, name, not_defined(name));
}

// A name the head's table holds but this evaluator does not call is Python's alone, so it is sent to the python
// evaluator rather than read as undefined.
value global_head_member(parser &p, std::string_view head, std::string_view member)
{
    const std::string spelling = std::string(head) + '.' + std::string(member);
    if(!listed(head_names(head), member))
        return p.fail(not_defined(spelling), diagnostic_code::undefined_property);
    if(const std::optional<double> constant = constant_named(member))
        return real_result(p, *constant);
    if(!core_calls(member))
        return p.fail_unsupported("unsupported function '" + spelling + "' — use eval-python");
    if(!p.at(token_kind::lparen))
        return p.fail(uncalled_function(spelling));
    return call_name(p, member);
}

}
