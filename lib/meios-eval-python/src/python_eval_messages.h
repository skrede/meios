#ifndef HPP_GUARD_MEIOS_EVAL_PYTHON_EVAL_MESSAGES_H
#define HPP_GUARD_MEIOS_EVAL_PYTHON_EVAL_MESSAGES_H

#include "python_eval_namespace.h"

#include "meios/xacro/eval_scope.h"

#include "meios/diagnostic/level.h"
#include "meios/diagnostic/diagnostic_code.h"
#include "meios/diagnostic/source_location.h"

#include <pybind11/embed.h>

#include <string>
#include <cstddef>

namespace meios::detail
{

inline std::string joined_parts(const pybind11::list &parts)
{
    std::string text;
    for(std::size_t at = 0; at < parts.size(); ++at)
        text += (at == 0 ? "" : " ") + pybind11::str(parts[at]).cast<std::string>();
    return text;
}

inline bool collection(const pybind11::handle &one)
{
    return pybind11::isinstance<pybind11::list>(one) || pybind11::isinstance<pybind11::tuple>(one) || pybind11::isinstance<pybind11::dict>(one)
        || pybind11::isinstance<pybind11::set>(one) || pybind11::isinstance<pybind11::frozenset>(one);
}

// The text may also come as the keyword msg. Every other keyword is accepted and changes nothing, as in xacro, except
// a color, which xacro looks up in a table and so refuses when it is a collection.
inline pybind11::list message_parts(yaml_context &ctx, const pybind11::args &positional, const pybind11::kwargs &keywords, const std::string &spelling)
{
    pybind11::list parts(positional);
    if(keywords.contains("msg"))
    {
        if(!parts.empty())
            throw refused_helper(ctx, diagnostic_code::expression_error, spelling + " receives its text twice, by position and as msg");
        parts.append(keywords["msg"]);
    }
    if(parts.empty())
        throw refused_helper(ctx, diagnostic_code::expression_error, spelling + " needs the text to write");
    if(keywords.contains("color") && collection(keywords["color"]))
        throw refused_helper(ctx, diagnostic_code::expression_error, "a color is named by a scalar, not by a collection");
    return parts;
}

inline pybind11::cpp_function logging_helper(yaml_context &ctx, level lvl, const std::string &spelling)
{
    return pybind11::cpp_function(
            [&ctx, lvl, spelling](const pybind11::args &positional, const pybind11::kwargs &keywords)
            {
                ctx.log.log(lvl, source_location{}, joined_parts(message_parts(ctx, positional, keywords, spelling)));
                return pybind11::str("");
            });
}

inline std::string document_named(const eval_scope &scope)
{
    if(scope.active_document().empty())
        return "a document read under no name";
    return scope.active_document().generic_string();
}

inline pybind11::cpp_function location_helper(yaml_context &ctx)
{
    return pybind11::cpp_function(
            [&ctx](const pybind11::args &positional, const pybind11::kwargs &keywords)
            {
                if(!positional.empty())
                    throw refused_helper(ctx, diagnostic_code::expression_error, "xacro.print_location takes no positional argument");
                for(const auto &item : keywords)
                    if(const std::string named = pybind11::str(item.first); named != "print_location" && named != "file")
                        throw refused_helper(ctx, diagnostic_code::expression_error, "xacro.print_location has no parameter '" + named + "'");
                ctx.log.log(level::info, source_location{}, "the expansion reached this expression while reading " + document_named(ctx.scope));
                return pybind11::str("");
            });
}

inline pybind11::cpp_function fatal_helper(yaml_context &ctx)
{
    return pybind11::cpp_function(
            [&ctx](const pybind11::args &positional, const pybind11::kwargs &keywords) -> pybind11::object
            {
                if(!keywords.empty())
                    throw refused_helper(ctx, diagnostic_code::expression_error,
                                         "xacro.fatal has no parameter '" + pybind11::str(keywords.begin()->first).cast<std::string>() + "'");
                const std::string text = joined_parts(pybind11::list(positional));
                throw refused_helper(ctx, diagnostic_code::expression_error,
                                     "the document stopped its expansion with xacro.fatal" + (text.empty() ? std::string() : ": " + text));
            });
}

}

#endif
