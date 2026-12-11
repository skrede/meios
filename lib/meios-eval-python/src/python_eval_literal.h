#ifndef HPP_GUARD_MEIOS_EVAL_PYTHON_EVAL_LITERAL_H
#define HPP_GUARD_MEIOS_EVAL_PYTHON_EVAL_LITERAL_H

#include "meios/xacro/container_marker.h"

#include <pybind11/embed.h>

#include <string>
#include <utility>

namespace meios::detail
{

inline bool delimits_container(char c)
{
    return c == plain_container_marker || c == yaml_container_marker;
}

inline pybind11::object wrap_yaml(const pybind11::dict &priv, pybind11::object plain)
{
    if(pybind11::isinstance<pybind11::dict>(plain))
        return priv["_YamlDict"](std::move(plain));
    if(pybind11::isinstance<pybind11::list>(plain))
        return priv["_YamlList"](std::move(plain));
    return plain;
}

// Only a marker-wrapped string is read back as a container, its marker selecting the reconstruction; any other string
// stays verbatim, so an author's "[1, 2]" or "[inf]" stays a string, as in xacro's _eval_literal.
inline pybind11::object rehydrate(const pybind11::dict &priv, const std::string &text)
{
    if(marks_null(text))
        return pybind11::none();
    if(marks_nonfinite(text))
        return pybind11::float_(nonfinite_real(text));
    if(text.size() < 2 || text.front() != text.back() || !delimits_container(text.front()))
        return pybind11::str(text);
    const std::string inner = text.substr(1, text.size() - 2);
    try
    {
        pybind11::object parsed = priv["_read_container"](inner);
        if(pybind11::isinstance<pybind11::dict>(parsed) || pybind11::isinstance<pybind11::list>(parsed)
            || pybind11::isinstance<pybind11::tuple>(parsed) || pybind11::isinstance<pybind11::set>(parsed))
            return text.front() == yaml_container_marker ? wrap_yaml(priv, parsed) : parsed;
    }
    catch(pybind11::error_already_set &)
    {
    }
    return pybind11::str(inner);
}

}

#endif
