#ifndef HPP_GUARD_MEIOS_EVAL_PYTHON_EVAL_HELPERS_H
#define HPP_GUARD_MEIOS_EVAL_PYTHON_EVAL_HELPERS_H

#include "python_eval_messages.h"
#include "python_eval_tokenize.h"
#include "python_eval_namespace.h"

#include "meios/xacro/value.h"
#include "meios/xacro/eval_scope.h"
#include "meios/xacro/value_render.h"

#include "meios/io/directory_source.h"

#include "meios/diagnostic/level.h"
#include "meios/diagnostic/diagnostic_code.h"

#include <pybind11/embed.h>

#include <string>
#include <optional>
#include <filesystem>

namespace meios::detail
{

// The argument's text as the caller or its default wrote it: unlike the evaluation command, this helper never reads a
// number out of it.
inline pybind11::cpp_function argument_helper(yaml_context &ctx)
{
    return pybind11::cpp_function(
            [&ctx](const pybind11::object &named)
            {
                if(!pybind11::isinstance<pybind11::str>(named))
                    throw refused_helper(ctx, diagnostic_code::expression_error, "an argument is named by text, not by " + type_named(named));
                const std::string name             = named.cast<std::string>();
                const std::optional<value> bound   = ctx.scope.arguments().lookup(name);
                const std::optional<std::string> text = bound ? render_scalar(*bound) : std::nullopt;
                if(!text)
                    throw refused_helper(ctx, diagnostic_code::unresolved_arg,
                                         "the argument '" + name + "' has no value here: no caller supplied it, and no declaration the expansion has reached gives it a default");
                return pybind11::str(*text);
            });
}

// The reader resolves a relative name an unnamed document reads beside the configured directory, so a name joined
// here lands where a read of it would. Joining opens nothing.
inline std::filesystem::path document_directory(const eval_scope &scope)
{
    if(scope.active_document().empty())
        return absolute_base(scope.unnamed_document_directory());
    return absolute_base(scope.active_document()).parent_path();
}

inline std::string joined_filename(yaml_context &ctx, const std::string &spec)
{
    if(spec.starts_with("package://") || spec.starts_with("$(find "))
        throw refused_helper(ctx, diagnostic_code::unsupported_expression,
                             "'" + spec + "' locates a file in a package rather than beside the document, so abs_filename does not join it");
    const std::filesystem::path spelled(spec);
    if(spelled.is_absolute())
        return spec;
    if(ctx.scope.active_document_served_as_bytes())
        throw refused_helper(ctx, diagnostic_code::expression_error,
                             "a document served as bytes has no directory to join '" + spec + "' with; name a file of its package as package://<package>/<path>");
    const std::filesystem::path base = document_directory(ctx.scope);
    if(base.empty())
        throw refused_helper(ctx, diagnostic_code::expression_error, "a document read under no name has no directory to join '" + spec + "' with");
    return (base / spelled).generic_string();
}

inline pybind11::cpp_function filename_helper(yaml_context &ctx)
{
    return pybind11::cpp_function(
            [&ctx](const pybind11::object &spec)
            {
                if(!pybind11::isinstance<pybind11::str>(spec))
                    throw refused_helper(ctx, diagnostic_code::expression_error, "a file name is text, not " + type_named(spec));
                return pybind11::str(joined_filename(ctx, spec.cast<std::string>()));
            });
}

inline pybind11::cpp_function dotify_helper(const pybind11::dict &priv, yaml_context &ctx)
{
    return pybind11::cpp_function(
            [priv, &ctx](const pybind11::object &mapping)
            {
                if(!pybind11::isinstance<pybind11::dict>(mapping))
                    throw refused_helper(ctx, diagnostic_code::expression_error, "dotify reads a mapping, not " + type_named(mapping));
                return priv["_YamlDict"](mapping);
            });
}

// Compiled, so the python. namespace hands out no function whose defining globals are the privileged namespace. A
// class's own type is the metaclass, whose three-argument call builds a class from string-keyed members, so a call of
// any arity but one fails its signature and the type of a class is refused.
inline pybind11::cpp_function one_argument_type()
{
    return pybind11::cpp_function(
            [](const pybind11::object &of)
            {
                pybind11::type answer = pybind11::type::of(of);
                if(PyType_IsSubtype(reinterpret_cast<PyTypeObject *>(answer.ptr()), &PyType_Type))
                    throw pybind11::type_error("meios answers the type of a value, never of a class");
                return answer;
            });
}

inline pybind11::dict xacro_helpers(const pybind11::dict &priv, yaml_context &ctx)
{
    pybind11::dict helpers;
    helpers["arg"]            = argument_helper(ctx);
    helpers["abs_filename"]   = filename_helper(ctx);
    helpers["dotify"]         = dotify_helper(priv, ctx);
    helpers["message"]        = logging_helper(ctx, level::info, "xacro.message");
    helpers["warning"]        = logging_helper(ctx, level::warn, "xacro.warning");
    helpers["error"]          = logging_helper(ctx, level::warn, "xacro.error");
    helpers["print_location"] = location_helper(ctx);
    helpers["fatal"]          = fatal_helper(ctx);
    helpers["tokenize"]       = tokenize_helper(priv, ctx);
    return helpers;
}

// Every name an expression sees besides its scope, the resource helper aside: a tagged YAML scalar is evaluated over
// exactly these, so it reads no property and loads no further document.
inline pybind11::dict global_table(const pybind11::dict &priv, const pybind11::dict &helpers)
{
    pybind11::dict names  = priv["math_names"]().cast<pybind11::dict>();
    names["math"]         = priv["math_namespace"]();
    names["python"]       = priv["python_namespace"](one_argument_type());
    names["abs_filename"] = helpers["abs_filename"];
    names["dotify"]       = helpers["dotify"];
    names["xacro"]        = priv["types"].attr("SimpleNamespace")(**helpers);
    return names;
}

}

#endif
