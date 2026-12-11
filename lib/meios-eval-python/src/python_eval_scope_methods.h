#ifndef HPP_GUARD_MEIOS_EVAL_PYTHON_EVAL_SCOPE_METHODS_H
#define HPP_GUARD_MEIOS_EVAL_PYTHON_EVAL_SCOPE_METHODS_H

#include <pybind11/embed.h>

namespace meios::detail
{

// Read past the class's own missing-attribute method, so a lookup never re-enters it.
inline pybind11::object own_member(const pybind11::handle &self, const char *name)
{
    pybind11::object found = pybind11::reinterpret_steal<pybind11::object>(PyObject_GenericGetAttr(self.ptr(), pybind11::str(name).ptr()));
    if(!found)
        throw pybind11::error_already_set();
    return found;
}

inline pybind11::object forward_missing_key(const pybind11::handle &self, const pybind11::object &name)
{
    return own_member(self, "_read")(name);
}

inline pybind11::object forward_missing_attribute(const pybind11::handle &self, const pybind11::object &item)
{
    return own_member(self, "__meios_member__")(item);
}

using scope_method = pybind11::object (*)(const pybind11::handle &, const pybind11::object &);

inline void attach_method(const pybind11::object &cls, const char *name, scope_method body)
{
    cls.attr(name) = pybind11::cpp_function(body, pybind11::is_method(cls), pybind11::name(name));
}

// Compiled, so no frame whose globals hold the real builtins lies beneath a property a scope read evaluates. Neither
// method captures anything: a class of the per-evaluation namespace holding a closure over that namespace would be a
// reference cycle the collector cannot see through compiled code.
inline void attach_scope_methods(const pybind11::dict &priv)
{
    attach_method(priv["_ScopeGlobals"], "__missing__", forward_missing_key);
    attach_method(priv["_ScopeNamespace"], "__getattr__", forward_missing_attribute);
}

}

#endif
