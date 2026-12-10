#ifndef HPP_GUARD_MEIOS_XACRO_REFERENCE_NAMES_H
#define HPP_GUARD_MEIOS_XACRO_REFERENCE_NAMES_H

#include <span>
#include <limits>
#include <algorithm>
#include <string_view>

namespace meios::detail
{

// Every public name of Python's mathematics module, taken from Python 3.14. The evaluation command
// resolves each before an argument, and the python evaluator binds each bare.
inline constexpr std::string_view mathematics_names[] = {
        "acos",    "acosh",    "asin",  "asinh",   "atan",      "atan2", "atanh",     "cbrt",   "ceil",    "comb",  "copysign", "cos",  "cosh",  "degrees", "dist",      "e",
        "erf",     "erfc",     "exp",   "exp2",    "expm1",     "fabs",  "factorial", "floor",  "fma",     "fmod",  "frexp",    "fsum", "gamma", "gcd",     "hypot",     "inf",
        "isclose", "isfinite", "isinf", "isnan",   "isqrt",     "lcm",   "ldexp",     "lgamma", "log",     "log10", "log1p",    "log2", "modf",  "nan",     "nextafter", "perm",
        "pi",      "pow",      "prod",  "radians", "remainder", "sin",   "sinh",      "sqrt",   "sumprod", "tan",   "tanh",     "tau",  "trunc", "ulp"};

struct global_constant
{
    std::string_view name;
    double number;
};

// The constants xacro's global table takes from Python's mathematics module; the built-in evaluator reads each bare,
// through an include namespace and under math.
inline constexpr global_constant global_constants[] = {{"pi", 3.141592653589793},
                                                       {"e", 2.718281828459045},
                                                       {"tau", 6.283185307179586},
                                                       {"inf", std::numeric_limits<double>::infinity()},
                                                       {"nan", std::numeric_limits<double>::quiet_NaN()}};

// The functions the built-in evaluator calls; each other name is left to the python evaluator.
inline constexpr std::string_view core_functions[] = {"abs",   "acos", "asin", "atan",    "atan2", "ceil", "cos", "degrees",
                                                      "floor", "max",  "min",  "radians", "sin",   "sqrt", "tan"};

// The two namespaces of xacro's global table, read as a dotted head when nothing in scope binds the name.
inline constexpr std::string_view global_heads[] = {"math", "python"};

// Every namespace of xacro's global table, each of which holds names.
inline constexpr std::string_view global_namespaces[] = {"math", "python", "xacro"};

// The python namespace of xacro's global table under the pinned interpreter.
inline constexpr std::string_view python_namespace_names[] = {
        "False",     "True",     "abs",   "all",        "any",        "bool",   "complex", "dict", "divmod", "enumerate", "filter", "float",
        "frozenset", "hash",     "int",   "isinstance", "issubclass", "len",    "list",    "map",  "max",    "min",       "ord",    "range",
        "repr",      "reversed", "round", "set",        "slice",      "sorted", "str",     "sum",  "tuple",  "type",      "vars",   "zip"};

// The table of built-ins beneath every property, from xacro's create_global_symbols under the
// pinned interpreter; tests/golden/oracle/global_symbols.cases records them.
inline constexpr std::string_view root_symbols[] = {"False",  "True",      "abs_filename", "acos", "acosh",     "asin",     "asinh",  "atan",    "atan2",  "atanh",     "bool",  "cbrt",
                                                    "ceil",   "comb",      "copysign",     "cos",  "cosh",      "degrees",  "dict",   "dist",    "dotify", "e",         "erf",   "erfc",
                                                    "exp",    "exp2",      "expm1",        "fabs", "factorial", "float",    "floor",  "fma",     "fmod",   "frexp",     "fsum",  "gamma",
                                                    "gcd",    "hypot",     "inf",          "int",  "isclose",   "isfinite", "isinf",  "isnan",   "isqrt",  "lcm",       "ldexp", "len",
                                                    "lgamma", "list",      "load_yaml",    "log",  "log10",     "log1p",    "log2",   "map",     "math",   "max",       "min",   "modf",
                                                    "nan",    "nextafter", "perm",         "pi",   "pow",       "prod",     "python", "radians", "range",  "remainder", "round", "sin",
                                                    "sinh",   "sorted",    "sqrt",         "str",  "sumprod",   "tan",      "tanh",   "tau",     "trunc",  "ulp",       "xacro"};

// The builtins the python evaluator's guard prelude binds bare.
inline constexpr std::string_view python_builtins[] = {"abs",  "min",   "max", "round", "len",    "str",   "int",       "float", "bool", "list",
                                                       "dict", "tuple", "set", "sum",   "sorted", "range", "enumerate", "zip",   "any",  "all"};

// Python's hard keywords, its keyword.kwlist under Python 3.14; a soft keyword such as match is a name.
inline constexpr std::string_view python_keywords[] = {"False",  "None",     "True", "and",    "as",      "assert", "async",  "await",  "break", "class",  "continue", "def",
                                                       "del",    "elif",     "else", "except", "finally", "for",    "from",   "global", "if",    "import", "in",       "is",
                                                       "lambda", "nonlocal", "not",  "or",     "pass",    "raise",  "return", "try",    "while", "with",   "yield"};

inline bool listed(std::span<const std::string_view> names, std::string_view name)
{
    return std::ranges::find(names, name) != names.end();
}

}

#endif
