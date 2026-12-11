#ifndef HPP_GUARD_MEIOS_EVAL_PYTHON_EVAL_TOKENIZE_H
#define HPP_GUARD_MEIOS_EVAL_PYTHON_EVAL_TOKENIZE_H

#include "python_eval_namespace.h"

#include "meios/detail/article.h"

#include "meios/diagnostic/diagnostic_code.h"

#include <pybind11/embed.h>

#include <string>
#include <cstddef>
#include <optional>
#include <string_view>

namespace meios::detail
{

constexpr std::string_view class_operators = "[]&~|";

inline bool leads_class(std::string_view separators, std::size_t at)
{
    return at == 0 || (at == 1 && separators[0] == '^');
}

// xacro writes the separators into one regular-expression character class. A bracket that would close the class
// early would let the rest of the text be read as a pattern of its own, so it is refused; the operators a class
// knows besides a leading caret and a range dash are escaped, and an escape the author wrote is kept whole.
inline std::optional<std::string> separator_class(std::string_view separators)
{
    std::string pattern = "[";
    for(std::size_t at = 0; at < separators.size(); at += separators[at] == '\\' ? 2U : 1U)
    {
        const char one = separators[at];
        if((one == '\\' && at + 1 == separators.size()) || (one == ']' && !leads_class(separators, at)))
            return std::nullopt;
        if(one == '\\')
            pattern += separators.substr(at, 2);
        else
            pattern += class_operators.find(one) == std::string_view::npos ? std::string(1, one) : std::string{'\\', one};
    }
    return pattern + "]";
}

inline std::string type_named(const pybind11::handle &one)
{
    return with_article(pybind11::type::handle_of(one).attr("__name__").cast<std::string>());
}

// A number names the separator its spelling writes, as the built-in evaluator reads it.
inline std::string separator_text(yaml_context &ctx, const pybind11::object &sep)
{
    if(pybind11::isinstance<pybind11::str>(sep))
        return sep.cast<std::string>();
    if(pybind11::isinstance<pybind11::int_>(sep) || pybind11::isinstance<pybind11::float_>(sep))
        return pybind11::str(sep).cast<std::string>();
    throw refused_helper(ctx, diagnostic_code::expression_error, "a separator set is text, not " + type_named(sep));
}

inline pybind11::list split_text(const pybind11::dict &priv, const pybind11::object &text, const std::string &pattern, const pybind11::object &skip_empty)
{
    const pybind11::list fields = priv["re"].attr("split")(pattern, text);
    const int skip              = PyObject_IsTrue(skip_empty.ptr());
    if(skip < 0)
        throw pybind11::error_already_set();
    pybind11::list kept;
    for(const pybind11::handle field : fields)
        if(skip == 0 || pybind11::len(field) != 0)
            kept.append(field);
    return kept;
}

inline pybind11::cpp_function tokenize_helper(const pybind11::dict &priv, yaml_context &ctx)
{
    return pybind11::cpp_function(
            [priv, &ctx](const pybind11::object &text, const pybind11::object &sep, const pybind11::object &skip_empty)
            {
                if(!pybind11::isinstance<pybind11::str>(text))
                    throw refused_helper(ctx, diagnostic_code::expression_error, "xacro.tokenize splits text, not " + type_named(text));
                const std::string separators = separator_text(ctx, sep);
                if(separators.empty())
                    throw refused_helper(ctx, diagnostic_code::expression_error, "an empty separator set does not split a string");
                const std::optional<std::string> pattern = separator_class(separators);
                if(!pattern)
                    throw refused_helper(ctx, diagnostic_code::expression_error, "the separator set '" + separators + "' closes its character class before its end");
                return split_text(priv, text, *pattern, skip_empty);
            },
            pybind11::arg("s"), pybind11::arg("sep") = ",; ", pybind11::arg("skip_empty") = true);
}

}

#endif
