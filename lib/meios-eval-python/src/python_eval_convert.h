#ifndef HPP_GUARD_MEIOS_EVAL_PYTHON_EVAL_CONVERT_H
#define HPP_GUARD_MEIOS_EVAL_PYTHON_EVAL_CONVERT_H

#include "python_eval_literal.h"

#include "meios/xacro/value.h"
#include "meios/xacro/eval_scope.h"
#include "meios/xacro/value_render.h"
#include "meios/xacro/container_marker.h"

#include "meios/xacro/detail/text_form.h"

#include "meios/detail/article.h"

#include <pybind11/embed.h>

#include <cmath>
#include <string>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <string_view>

namespace meios::detail
{

inline bool is_yaml_wrapper(const pybind11::dict &priv, const pybind11::object &obj)
{
    const pybind11::object mapping  = priv["_YamlDict"];
    const pybind11::object sequence = priv["_YamlList"];
    return pybind11::isinstance(obj, mapping) || pybind11::isinstance(obj, sequence);
}

inline pybind11::object to_py_object(const pybind11::dict &priv, const value &bound)
{
    if(std::optional<std::string> text = bound.text())
        return rehydrate(priv, *text);
    if(std::optional<bool> flag = bound.boolean())
        return pybind11::bool_(*flag);
    if(std::optional<std::int64_t> number = bound.integer())
        return pybind11::int_(*number);
    if(std::optional<double> number = bound.real())
        return pybind11::float_(*number);
    if(std::optional<wide_integer> number = bound.wide())
        return pybind11::int_(pybind11::str(number->spelling()));
    return pybind11::none();
}

inline bool is_namespace(const pybind11::dict &priv, const pybind11::object &result)
{
    const pybind11::object types = priv["types"];
    return pybind11::isinstance(result, types.attr("SimpleNamespace")) || pybind11::isinstance(result, types.attr("ModuleType"))
        || pybind11::isinstance(result, priv["_ScopeNamespace"]);
}

// A builtin's __self__ is its module for a plain function but the receiving value for a bound operation.
inline bool is_bound_operation(const pybind11::dict &priv, const pybind11::object &result)
{
    const pybind11::object types = priv["types"];
    if(pybind11::isinstance(result, types.attr("MethodType")) || pybind11::isinstance(result, types.attr("MethodWrapperType")))
        return true;
    const pybind11::object b = priv["builtins"];
    const pybind11::tuple values =
            pybind11::make_tuple(b.attr("str"), b.attr("bytes"), b.attr("int"), b.attr("float"), b.attr("complex"), b.attr("list"), b.attr("dict"),
                                 b.attr("tuple"), b.attr("set"), b.attr("frozenset"));
    return pybind11::isinstance(result, types.attr("BuiltinMethodType")) && pybind11::isinstance(result.attr("__self__"), values);
}

inline std::string without_text_form(const pybind11::dict &priv, std::string_view expr, const pybind11::object &result)
{
    if(is_namespace(priv, result))
        return named_without_text(expr, "a namespace") + "; read one of its names as " + std::string(expr) + ".<name>";
    if(is_bound_operation(priv, result))
        return named_without_text(expr, "a bound operation") + "; call it with its arguments";
    if(PyCallable_Check(result.ptr()) != 0)
        return named_without_text(expr, "a function") + "; call it with its arguments";
    return with_article(pybind11::type::handle_of(result).attr("__name__").cast<std::string>()) + " value " + std::string(no_text_form);
}

inline std::string real_text(double number)
{
    std::string spelled = *render_scalar(value{ number });
    return std::isfinite(number) ? spelled : nonfinite_marker + spelled;
}

// bool precedes int, as Python's bool subtypes int, and the yaml wrappers precede the plain containers, whose
// checks match subclasses. Any other type refuses, since its str() can write heap addresses into a document. A null
// crosses as the lone null marker and a non-finite real behind the non-finite marker, so each keeps its kind.
inline std::string format_result(const pybind11::dict &priv, std::string_view expr, const pybind11::object &result)
{
    if(result.is_none())
        return std::string(1, null_marker);
    if(pybind11::isinstance<pybind11::str>(result))
        return result.cast<std::string>();
    if(pybind11::isinstance<pybind11::bool_>(result))
        return *render_scalar(value{ result.cast<bool>() });
    if(pybind11::isinstance<pybind11::float_>(result))
        return real_text(result.cast<double>());
    if(is_yaml_wrapper(priv, result))
        return yaml_container_marker + pybind11::str(result).cast<std::string>() + yaml_container_marker;
    if(pybind11::isinstance<pybind11::list>(result) || pybind11::isinstance<pybind11::dict>(result)
        || pybind11::isinstance<pybind11::tuple>(result) || pybind11::isinstance<pybind11::set>(result))
        return plain_container_marker + pybind11::str(result).cast<std::string>() + plain_container_marker;
    if(pybind11::isinstance<pybind11::int_>(result))
        return pybind11::str(result).cast<std::string>();
    throw std::runtime_error(without_text_form(priv, expr, result));
}

}

#endif
