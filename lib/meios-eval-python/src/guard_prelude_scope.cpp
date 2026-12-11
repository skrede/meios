#include "guard_prelude.h"

#include <string>
#include <string_view>

namespace meios::detail
{

namespace
{

std::string_view scope_reads()
{
    return "_ABSENT = object()\n"
           "\n"
           "class _ScopeReadFailed(Exception):\n"
           "    pass\n"
           "\n"
           "# An expression is evaluated over its table as globals, so every name read at any depth of\n"
           "# the expression, a lambda or a generator body included, is looked up here, the scope\n"
           "# before the mathematics names and helpers and both before the builtins.\n"
           "class _ScopeGlobals(dict):\n"
           "    __slots__ = ('_read', '_fallback')\n"
           "\n"
           "    def __missing__(self, name):\n"
           "        found = self._read(name)\n"
           "        if found is not _ABSENT:\n"
           "            return found\n"
           "        if name in self._fallback:\n"
           "            return self._fallback[name]\n"
           "        raise KeyError(name)\n"
           "\n";
}

std::string_view scope_namespace_class()
{
    return "class _ScopeNamespace:\n"
           "    __slots__ = ('__meios_member__', '__meios_fallback__', '__meios_truth__')\n"
           "\n"
           "    def __bool__(self):\n"
           "        return object.__getattribute__(self, '__meios_truth__')\n"
           "\n"
           "    def __getattr__(self, item):\n"
           "        found = object.__getattribute__(self, '__meios_member__')(item)\n"
           "        if found is not _ABSENT:\n"
           "            return found\n"
           "        for names in object.__getattribute__(self, '__meios_fallback__'):\n"
           "            if item in names:\n"
           "                return names[item]\n"
           "        raise NameError(\"nothing in scope binds '\" + item + \"'\")\n"
           "\n";
}

std::string_view yaml_loading()
{
    return "class _Tagged:\n"
           "    __slots__ = ('text', 'factor')\n"
           "\n"
           "    def __init__(self, text, factor):\n"
           "        self.text = text\n"
           "        self.factor = factor\n"
           "\n"
           "# A tagged text is only recorded here; it is evaluated once the whole document is parsed.\n"
           "def _unit(factor):\n"
           "    def _construct(loader, node):\n"
           "        return _Tagged(loader.construct_scalar(node), factor)\n"
           "    return _construct\n"
           "\n"
           "def parse_yaml(text):\n"
           "    import yaml\n"
           "    for tag, factor in _UNITS:\n"
           "        yaml.SafeLoader.add_constructor(tag, _unit(factor))\n"
           "    return yaml.load(text, Loader=yaml.SafeLoader)\n"
           "\n"
           "def _key_hint(keys):\n"
           "    names = sorted(str(k) for k in keys)\n"
           "    if not names:\n"
           "        return 'it is empty'\n"
           "    shown = 'keys are: ' + ', '.join(names[:6])\n"
           "    if len(names) > 6:\n"
           "        return shown + ' (+' + str(len(names) - 6) + ' more)'\n"
           "    return shown\n"
           "\n";
}

// repr() writes a non-finite float as a bare name, so a container holding one is read back by turning those two names
// into constants first; literal_eval then reads the tree, and nothing in the text is evaluated.
std::string_view container_reading()
{
    return "class _NonFiniteNames(ast.NodeTransformer):\n"
           "    def visit_Name(self, node):\n"
           "        if node.id in ('inf', 'nan'):\n"
           "            return ast.copy_location(ast.Constant(float(node.id)), node)\n"
           "        return node\n"
           "\n"
           "def _read_container(text):\n"
           "    return ast.literal_eval(_NonFiniteNames().visit(ast.parse(text, mode='eval')))\n"
           "\n";
}

std::string_view yaml_list_class()
{
    return "# Ported near-verbatim from ros/xacro at revision\n"
           "# da4b3849f8320903d625250089f67f0632be86f2, xacro/__init__.py:81-110.\n"
           "class _YamlList(list):\n"
           "    @staticmethod\n"
           "    def wrap(item):\n"
           "        if isinstance(item, dict):\n"
           "            return _YamlDict(item)\n"
           "        if isinstance(item, list):\n"
           "            return _YamlList(item)\n"
           "        return item\n"
           "\n"
           "    def __getitem__(self, idx):\n"
           "        return _YamlList.wrap(list.__getitem__(self, idx))\n"
           "\n"
           "    def __iter__(self):\n"
           "        for item in list.__iter__(self):\n"
           "            yield _YamlList.wrap(item)\n"
           "\n";
}

std::string_view yaml_dict_class()
{
    return "class _YamlDict(dict):\n"
           "    def __getattr__(self, item):\n"
           "        try:\n"
           "            return _YamlList.wrap(dict.__getitem__(self, item))\n"
           "        except KeyError:\n"
           "            raise AttributeError(\"key '\" + str(item) + \"' is not present; \"\n"
           "                                 + _key_hint(self.keys())) from None\n"
           "\n"
           "    # The alias makes subscript and dotted access one operation, so provenance and the\n"
           "    # missing-key diagnostic reach both spellings.\n"
           "    __getitem__ = __getattr__\n";
}

}

std::string scope_prelude_source()
{
    std::string text;
    for(const std::string_view part : {scope_reads(), scope_namespace_class(), yaml_loading(), container_reading(), yaml_list_class(), yaml_dict_class()})
        text += part;
    return text;
}

}
