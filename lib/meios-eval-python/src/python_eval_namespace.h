#ifndef HPP_GUARD_MEIOS_EVAL_PYTHON_EVAL_NAMESPACE_H
#define HPP_GUARD_MEIOS_EVAL_PYTHON_EVAL_NAMESPACE_H

#include "guard_prelude.h"
#include "python_eval_scope_methods.h"

#include "meios/xacro/eval_scope.h"
#include "meios/xacro/core_evaluator.h"
#include "meios/xacro/eval_failure_kind.h"

#include "meios/diagnostic/level.h"
#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/diagnostic_code.h"
#include "meios/diagnostic/source_location.h"

#include <pybind11/embed.h>

#include <string>
#include <optional>
#include <string_view>

namespace meios::detail
{

constexpr std::string_view uncontained_rule = "uncontained-yaml-path";

struct yaml_context
{
    log_sink &log;
    const eval_scope &scope;
    std::optional<std::string> rule;
    std::optional<eval_failure_kind> reported;
};

inline pybind11::dict privileged_namespace()
{
    pybind11::dict priv;
    pybind11::exec(std::string(guard_prelude_source()), priv);
    attach_scope_methods(priv);
    return priv;
}

// Python hands the guard each name already normalized, so boundness is asked of the name Python
// reads, not of the written text.
inline pybind11::cpp_function bound_names(const eval_scope &scope)
{
    return pybind11::cpp_function([&scope](const std::string &name) { return scope.contains(name); });
}

inline std::string refusal_rule(const pybind11::dict &priv, std::string_view expr, const pybind11::object &bound)
{
    pybind11::object rule = priv["check_expression"](pybind11::str(std::string(expr)), bound);
    return rule.cast<std::string>();
}

inline pybind11::error_already_set raised(const pybind11::handle &type, const std::string &message)
{
    pybind11::set_error(type, message.c_str());
    return pybind11::error_already_set();
}

// The helper's record is the failure's one record, so the raise it returns ends the evaluation on the recorded kind
// even where the expression would otherwise go on.
inline pybind11::error_already_set refused_helper(yaml_context &ctx, diagnostic_code code, const std::string &message)
{
    ctx.log.log(level::error, code, source_location{}, message);
    ctx.reported = eval_failure_kind::error;
    return raised(PyExc_ValueError, message);
}

// These two are the whole axis of variation between the evaluators: everything else an
// expression can see is built identically for both.
inline pybind11::object curated_builtins(const pybind11::dict &priv)
{
    return priv["allowed_builtins"]();
}

inline pybind11::object real_builtins()
{
    return pybind11::module_::import("builtins");
}

}

#endif
