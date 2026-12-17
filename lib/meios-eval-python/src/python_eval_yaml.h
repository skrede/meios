#ifndef HPP_GUARD_MEIOS_EVAL_PYTHON_EVAL_YAML_H
#define HPP_GUARD_MEIOS_EVAL_PYTHON_EVAL_YAML_H

#include "python_eval_tags.h"
#include "python_eval_convert.h"
#include "python_eval_namespace.h"

#include "meios/xacro/eval_scope.h"
#include "meios/xacro/eval_failure_kind.h"

#include "meios/diagnostic/level.h"
#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/diagnostic_code.h"
#include "meios/diagnostic/source_location.h"

#include <pybind11/embed.h>

#include <string>

namespace meios::detail
{

inline eval_failure_kind report_unread(log_sink &log, const std::string &spec, text_resource_failure why)
{
    if(why == text_resource_failure::exhausted)
    {
        log.log(level::error, diagnostic_code::expansion_budget_exceeded, source_location{},
                "the auxiliary document \"" + spec + "\" is larger than its loader's read ceiling; this load cannot continue");
        return eval_failure_kind::exhausted;
    }
    log.log(level::error, diagnostic_code::unresolved_asset, source_location{}, "cannot reach the auxiliary document \"" + spec + '"');
    return eval_failure_kind::error;
}

// The cause is recorded before the throw, so the outer handler classifies it without reading the exception's
// text; a containment refusal is reported there, any other unread document here, as the failure's one record.
inline pybind11::object fetch_and_parse(const pybind11::dict &priv, const pybind11::object &parse, yaml_context &ctx, const std::string &spec)
{
    const text_resource_result text = ctx.scope.load_text(spec);
    if(text)
        return wrap_yaml(priv, without_tags(priv, ctx, spec, parse(pybind11::str(*text))));
    if(text.error() == text_resource_failure::uncontained)
        ctx.rule = std::string(uncontained_rule);
    else
        ctx.reported = report_unread(ctx.log, spec, text.error());
    throw pybind11::value_error("cannot read the auxiliary document \"" + spec + '"');
}

// A compiled callable carries no defining-globals attribute, so the privileged namespace holding the real
// builtins and the yaml module is out of reach from the user namespace, not merely guarded.
inline pybind11::object yaml_helper(const pybind11::dict &priv, yaml_context &ctx)
{
    pybind11::object parse = priv["parse_yaml"];
    return pybind11::cpp_function([priv, parse, &ctx](const std::string &spec) { return fetch_and_parse(priv, parse, ctx, spec); });
}

}

#endif
