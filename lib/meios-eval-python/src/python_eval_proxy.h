#ifndef HPP_GUARD_MEIOS_EVAL_PYTHON_EVAL_PROXY_H
#define HPP_GUARD_MEIOS_EVAL_PYTHON_EVAL_PROXY_H

#include "python_eval_yaml.h"
#include "python_eval_convert.h"
#include "python_eval_helpers.h"
#include "python_eval_namespace.h"

#include "meios/xacro/eval_scope.h"
#include "meios/xacro/scope_chain.h"
#include "meios/xacro/scope_namespace.h"
#include "meios/xacro/eval_failure_kind.h"

#include "meios/xacro/detail/scope_read.h"
#include "meios/xacro/detail/scope_entry.h"

#include <pybind11/embed.h>

#include <string>
#include <cstddef>
#include <optional>

namespace meios::detail
{

inline pybind11::object namespace_proxy(const pybind11::dict &priv, yaml_context &ctx, const scope_namespace &space, const pybind11::tuple &fallback);

// The interpreter's frames stay on the stack beneath a read, so a read is charged them: in unoptimized builds one
// interpreter level takes a little over 47 units of the ceiling, 19 of which the deferred read already charges.
inline constexpr std::size_t python_read_nesting = 29;

// A failed read has already logged its one record, so it raises an error no missing-key lookup takes: Python
// would otherwise fall back to a same-named math name or builtin and render a wrong value silently.
inline std::optional<pybind11::object> scope_answer(const pybind11::dict &priv, yaml_context &ctx, const name_read &read)
{
    if(read.failed())
    {
        ctx.reported = read.failure;
        throw raised(priv["_ScopeReadFailed"], "a property this expression reads refused");
    }
    if(read.bound && read.bound->kind() == value_kind::timestamp)
        throw refused_helper(ctx, diagnostic_code::expression_error, "a property this expression reads holds a date or time, which does not cross into Python");
    if(read.bound)
        return to_py_object(priv, *read.bound);
    return std::nullopt;
}

inline std::optional<pybind11::object> table_answer(const pybind11::handle &names, const std::string &name)
{
    if(!names.contains(name))
        return std::nullopt;
    return pybind11::object(names[pybind11::str(name)]);
}

// The globals mapping answers from the helper names alone: the interpreter reads the builtins itself once the
// mapping reports the key missing.
inline pybind11::object scope_name_reader(const pybind11::dict &priv, yaml_context &ctx, const pybind11::tuple &fallback)
{
    return pybind11::cpp_function(
            [priv, &ctx, fallback](const std::string &name) -> pybind11::object
            {
                const name_read read = read_name(ctx.scope, name, python_read_nesting);
                if(const std::optional<scope_namespace> space = read.space ? ctx.scope.namespace_of(name) : std::nullopt)
                    return namespace_proxy(priv, ctx, *space, fallback);
                if(std::optional<pybind11::object> found = scope_answer(priv, ctx, read))
                    return *found;
                if(std::optional<pybind11::object> named = table_answer(fallback[0], name))
                    return *named;
                throw pybind11::key_error(name);
            });
}

inline pybind11::object namespace_member_reader(const pybind11::dict &priv, yaml_context &ctx, const scope_namespace &space, const pybind11::tuple &fallback)
{
    return pybind11::cpp_function(
            [priv, &ctx, space, fallback](const std::string &item) -> pybind11::object
            {
                const name_read read = read_member(ctx.scope, space, item, python_read_nesting);
                if(const std::optional<scope_namespace> inner = read.space ? ctx.scope.namespace_of(space, item) : std::nullopt)
                    return namespace_proxy(priv, ctx, *inner, fallback);
                if(std::optional<pybind11::object> found = scope_answer(priv, ctx, read))
                    return *found;
                for(const pybind11::handle names : fallback)
                    if(std::optional<pybind11::object> named = table_answer(names, item))
                        return *named;
                throw raised(PyExc_NameError, "nothing in scope binds '" + item + "'");
            });
}

inline pybind11::object namespace_proxy(const pybind11::dict &priv, yaml_context &ctx, const scope_namespace &space, const pybind11::tuple &fallback)
{
    pybind11::object proxy         = priv["_ScopeNamespace"]();
    proxy.attr("__meios_member__") = namespace_member_reader(priv, ctx, space, fallback);
    proxy.attr("__meios_truth__")  = pybind11::bool_(chain_access::holds_names(ctx.scope, space));
    return proxy;
}

inline pybind11::dict fallback_names(const pybind11::dict &priv, yaml_context &ctx)
{
    pybind11::dict helpers = xacro_helpers(priv, ctx);
    helpers["load_yaml"]   = yaml_helper(priv, ctx);
    pybind11::dict names   = global_table(priv, helpers);
    names["load_yaml"]     = helpers["load_yaml"];
    return names;
}

// The interpreter injects the real builtins into a globals mapping that lacks the key, so the chosen ones are
// stored first. The unrestricted backend's builtins are the module, whose names live in its __dict__.
inline pybind11::object scope_globals(const pybind11::dict &priv, yaml_context &ctx, const pybind11::object &builtins)
{
    const pybind11::dict names   = fallback_names(priv, ctx);
    const pybind11::object table = pybind11::isinstance<pybind11::dict>(builtins) ? builtins : builtins.attr("__dict__");
    pybind11::object globals     = priv["_ScopeGlobals"]();
    globals["__builtins__"]      = builtins;
    globals.attr("_read")        = scope_name_reader(priv, ctx, pybind11::make_tuple(names, table));
    return globals;
}

}

#endif
