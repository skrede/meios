#include "guard_prelude.h"

#include <string>
#include <string_view>

namespace meios::detail
{

namespace
{

std::string_view allowed_tables()
{
    return "import ast, math, re, types, builtins\n"
           "\n"
           "_ALLOWED = ('abs', 'min', 'max', 'round', 'len', 'str', 'int', 'float', 'bool', 'list', 'dict',\n"
           "            'map', 'tuple', 'set', 'sum', 'sorted', 'range', 'enumerate', 'zip', 'any', 'all')\n"
           "_MATH = tuple(n for n in dir(math) if n[0] != '_')\n"
           "_WITHHELD = frozenset(dir(builtins)) - frozenset(_ALLOWED) - frozenset(_MATH)\n"
           "_TRAVERSAL = ('format', 'format_map')\n"
           "_UNITS = (('!radians', 1.0),\n"
           "          ('!degrees', math.pi / 180.0),\n"
           "          ('!meters', 1.0),\n"
           "          ('!millimeters', 0.001),\n"
           "          ('!foot', 0.3048),\n"
           "          ('!inches', 0.0254))\n"
           "\n";
}

// The python. names are xacro's own table less one: the variable mapping of an object hands out its
// members under string keys, which no identifier walk sees.
std::string_view python_table()
{
    return "_PYTHON = ('list', 'dict', 'map', 'len', 'str', 'float', 'int', 'bool', 'True', 'False',\n"
           "           'min', 'max', 'round', 'abs', 'all', 'any', 'complex', 'divmod', 'enumerate',\n"
           "           'filter', 'frozenset', 'hash', 'isinstance', 'issubclass', 'ord', 'repr',\n"
           "           'reversed', 'slice', 'set', 'sum', 'tuple', 'type', 'zip', 'sorted', 'range')\n"
           "\n";
}

std::string_view table_builders()
{
    return "def allowed_builtins():\n"
           "    return {n: getattr(builtins, n) for n in _ALLOWED}\n"
           "\n"
           "def math_names():\n"
           "    return {n: getattr(math, n) for n in _MATH}\n"
           "\n"
           "def math_namespace():\n"
           "    return types.SimpleNamespace(**math_names())\n"
           "\n"
           "def python_namespace(type_of):\n"
           "    names = {n: getattr(builtins, n) for n in _PYTHON}\n"
           "    names['type'] = type_of\n"
           "    return types.SimpleNamespace(**names)\n"
           "\n";
}

}

std::string global_tables_source()
{
    std::string text;
    for(const std::string_view part : {allowed_tables(), python_table(), table_builders()})
        text += part;
    return text;
}

}
