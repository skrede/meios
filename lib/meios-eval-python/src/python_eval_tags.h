#ifndef HPP_GUARD_MEIOS_EVAL_PYTHON_EVAL_TAGS_H
#define HPP_GUARD_MEIOS_EVAL_PYTHON_EVAL_TAGS_H

#include "python_eval_helpers.h"
#include "python_eval_namespace.h"

#include "meios/xacro/eval_failure_kind.h"

#include "meios/diagnostic/level.h"
#include "meios/diagnostic/diagnostic_code.h"

#include <pybind11/embed.h>

#include <string>
#include <cstdint>
#include <algorithm>

namespace meios::detail
{

// The guard is handed exactly the text eval compiles: eval drops leading blanks that the guard's own parse would
// refuse as an indent, and a guard that failed to parse would pass the text on unchecked.
inline std::string tagged_text(const pybind11::handle &tag)
{
    const std::string text = tag.attr("text").cast<std::string>();
    return text.substr(std::min(text.find_first_not_of(" \t"), text.size()));
}

inline pybind11::object tag_operand(const pybind11::dict &priv, yaml_context &ctx, const pybind11::dict &names, const std::string &text)
{
    const std::string rule = refusal_rule(priv, text, pybind11::cpp_function([](const std::string &) { return false; }));
    if(!rule.empty())
    {
        ctx.log.log(level::error, "meios refused the unit-tagged YAML scalar \"" + text + "\": " + rule);
        ctx.reported = eval_failure_kind::refused;
        throw raised(PyExc_ValueError, rule);
    }
    pybind11::dict globals  = names.attr("copy")().cast<pybind11::dict>();
    globals["__builtins__"] = curated_builtins(priv);
    return priv["builtins"].attr("eval")(text, globals);
}

// A tagged scalar is evaluated only once the document is parsed, from here, so no frame of the YAML library or of the
// privileged namespace lies beneath the author's text while it runs.
inline pybind11::object tagged_real(const pybind11::dict &priv, yaml_context &ctx, const pybind11::dict &names, const pybind11::handle &tag)
{
    const std::string text = tagged_text(tag);
    const double factor    = tag.attr("factor").cast<double>();
    std::string message;
    try
    {
        return pybind11::float_(factor * priv["builtins"].attr("float")(tag_operand(priv, ctx, names, text)).cast<double>());
    }
    catch(pybind11::error_already_set &failed)
    {
        if(ctx.reported)
            throw;
        message = failed.what();
    }
    throw refused_helper(ctx, diagnostic_code::expression_error, "the unit-tagged YAML scalar \"" + text + "\" does not evaluate to a number: " + message);
}

inline pybind11::object resolved(const pybind11::object &leaf, pybind11::dict &seen, const pybind11::handle &node);

inline pybind11::list resolved_items(const pybind11::object &leaf, pybind11::dict &seen, const pybind11::handle &node, const pybind11::int_ &key)
{
    pybind11::list out;
    seen[key] = out;
    for(const pybind11::handle item : node)
        out.append(resolved(leaf, seen, item));
    return out;
}

inline pybind11::dict resolved_entries(const pybind11::object &leaf, pybind11::dict &seen, const pybind11::handle &node, const pybind11::int_ &key)
{
    pybind11::dict out;
    seen[key] = out;
    for(const auto &[name, item] : pybind11::reinterpret_borrow<pybind11::dict>(node))
        out[resolved(leaf, seen, name)] = resolved(leaf, seen, item);
    return out;
}

inline pybind11::object fresh(const pybind11::object &leaf, pybind11::dict &seen, const pybind11::handle &node, const pybind11::int_ &key)
{
    if(pybind11::isinstance<pybind11::dict>(node))
        return resolved_entries(leaf, seen, node, key);
    if(pybind11::isinstance<pybind11::list>(node))
        return resolved_items(leaf, seen, node, key);
    if(pybind11::isinstance<pybind11::tuple>(node))
        return pybind11::tuple(resolved_items(leaf, seen, node, key));
    if(pybind11::isinstance<pybind11::set>(node))
        return pybind11::set(resolved_items(leaf, seen, node, key));
    return leaf(node);
}

// Every node is resolved once, keyed by identity, so an alias costs one visit and a recursive document terminates.
inline pybind11::object resolved(const pybind11::object &leaf, pybind11::dict &seen, const pybind11::handle &node)
{
    const pybind11::int_ key(reinterpret_cast<std::uintptr_t>(node.ptr()));
    if(seen.contains(key))
        return seen[key];
    pybind11::object out = fresh(leaf, seen, node, key);
    seen[key]            = out;
    return out;
}

inline pybind11::object without_tags(const pybind11::dict &priv, yaml_context &ctx, const pybind11::object &parsed)
{
    const pybind11::dict names     = global_table(priv, xacro_helpers(priv, ctx));
    const pybind11::object tagged  = priv["_Tagged"];
    const pybind11::cpp_function leaf(
            [priv, &ctx, names, tagged](const pybind11::object &node)
            { return pybind11::isinstance(node, tagged) ? tagged_real(priv, ctx, names, node) : node; });
    pybind11::dict seen;
    return resolved(leaf, seen, parsed);
}

}

#endif
