#include "list_probe.h"
#include "xacro_include_tree.h"

#include <meios/xacro.h>

#include <meios/io/source_stack.h>

#include <meios/diagnostic/log_sink.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <filesystem>
#include <string_view>

using lists::resolve;
using lists::check_errors;
using lists::check_renders;

namespace
{

include_tree::expansion_result expanded(std::string_view body)
{
    const include_tree::tree held;
    held.write("w.xacro", include_tree::robot("<xacro:property name=\"w\" value=\"7\"/>"));
    const std::filesystem::path document = held.write("top.xacro", include_tree::robot(body));
    meios::log_sink silent;
    meios::source_stack sources{};
    return include_tree::expand_file(document, sources, silent);
}

std::string property(std::string_view name, std::string_view value)
{
    return "<xacro:property name=\"" + std::string(name) + "\" value=\"" + std::string(value) + "\"/>";
}

bool names_link(std::string_view properties, std::string_view expression, std::string_view name)
{
    return include_tree::renders_link(expanded(std::string(properties) + "<link name=\"${" + std::string(expression) + "}\"/>"), name);
}

}

TEST_CASE("a list comprehension keeps its element for each item whose conditions all hold", "[native][list][comprehension]")
{
    check_renders({{"[n for n in ['a', 'b', 'c'] if n in dict(a=1, c=2) and n != 'a']", "['c']"},
                   {"[x * 2 for x in [1, 2, 3] if x > 1 if x < 3]", "[4]"},
                   {"[x if x else 0 for x in [None, 2]]", "[0, 2]"},
                   {"[str(x) + 'm' for x in xs if not x == 2 or x is None]", "['1m', '3m', '4m']"},
                   {"[x for x in xs if [x] if '' or x - 1]", "[2, 3, 4]"}});
}

TEST_CASE("a comprehension runs over the elements of a list, the keys of a mapping and the characters of text", "[native][list][comprehension]")
{
    check_renders({{"[x for x in xs[1:] + [9]]", "[2, 3, 4, 9]"},
                   {"[c for c in 'ab']", "['a', 'b']"},
                   {"len([c for c in 'é日'])", "2"},
                   {"[k for k in dict(b=1, a=2)]", "['b', 'a']"},
                   {"[k for k in dict(b=1, a=2).keys()]", "['b', 'a']"},
                   {"[k for k in kit]", "['b', 'keys', 3]"},
                   {"[x for x in 5 in xs or [3]]", "[3]"}});
}

TEST_CASE("a comprehension is read inside another's element, iterable and conditions", "[native][list][comprehension]")
{
    check_renders({{"[[x + y for x in [1, 2]] for y in [10, 20]]", "[[11, 12], [21, 22]]"},
                   {"[y for y in [x for x in [1, 2]]]", "[1, 2]"},
                   {"[x for x in xs if x in [y * 2 for y in xs]]", "[2, 4]"},
                   {"[x for x in xs if [y for y in xs if y > x]]", "[1, 2, 3]"}});
}

TEST_CASE("a comprehension is a list to everything around it", "[native][list][comprehension]")
{
    check_renders({{"[x for x in xs][::-1][0]", "4"},
                   {"[x for x in xs[:2]] + [x for x in xs[2:]]", "[1, 2, 3, 4]"},
                   {"[x for x in xs] == xs", "True"},
                   {"3 in [x for x in xs]", "True"},
                   {"'%s' % [x for x in xs if x < 3]", "[1, 2]"},
                   {"'none' if not [x for x in xs if x > 9] else 'some'", "none"},
                   {"[r for r in loaded][1].b", "2"}});
}

TEST_CASE("a comprehension over nothing is empty and evaluates neither its element nor its conditions", "[native][list][comprehension]")
{
    check_renders({{"[undefined for x in []]", "[]"},
                   {"[undefined for x in '' if undefined]", "[]"},
                   {"[undefined for x in dict()]", "[]"},
                   {"[1 / 0 for x in xs if x > 9]", "[]"},
                   {"[x for x in xs if x > 3 if 1 / (4 - x - 1 + x)]", "[4]"},
                   {"[x for x in xs if False if undefined]", "[]"}});
}

TEST_CASE("items are visited in order and the conditions are read from left to right", "[native][list][comprehension]")
{
    check_errors({{"[1 / (x - 3) + len(1 if x > 3 else '') for x in xs]", "'/'"},
                  {"[len(1) for x in xs if undefined if 1 / 0]", "'undefined'"},
                  {"[undefined for x in xs if 1 / (x - 1)]", "'/'"}});
}

TEST_CASE("a loop variable reads its item's members and elements", "[native][list][comprehension]")
{
    check_renders({{"[x.b for x in loaded]", "[1, 2]"},
                   {"[x['b'] for x in loaded if x.b > 1]", "[2]"},
                   {"[c.lower() for c in 'AB']", "['a', 'b']"},
                   {"[p[0] for p in [[1, 2], [3]]]", "[1, 3]"},
                   {"[list(m.keys()) for m in [dict(a=1), dict()]]", "[['a'], []]"}});
}

TEST_CASE("a loop variable hides every other meaning of its name", "[native][list][comprehension]")
{
    check_renders({{"[xs for xs in xs]", "[1, 2, 3, 4]"},
                   {"[math for math in [1, 2] if math]", "[1, 2]"},
                   {"[pi for pi in [1]]", "[1]"},
                   {"[xacro == 1 for xacro in [1]]", "[True]"},
                   {"[len for len in [1]] + [len(xs)]", "[1, 4]"}});
    check_errors({{"[len(len) for len in [1]]", "not a function"}, {"[x() for x in [1]]", "not a function"}, {"[x for x in [1]] + [x]", "'x'"}, {"[x for x in [x]]", "'x'"}});
    CHECK_FALSE(resolve("[math.pi for math in [1]]").survived);
}

TEST_CASE("a loop variable named like an include namespace hides it", "[native][list][comprehension]")
{
    const std::string space = "<xacro:include filename=\"w.xacro\" ns=\"ns\"/>";
    CHECK(names_link(space, "[ns == 1 for ns in [1, 2]]", "[True, False]"));
    CHECK(names_link(space, "[1 for ns in [0, 2] if ns]", "[1]"));
    CHECK(names_link(space, "[not ns for ns in [0, 2]]", "[True, False]"));
    CHECK(names_link(space, "[ns and 3 for ns in [0, 2]]", "[0, 3]"));
    CHECK(names_link(space, "[ns.w + x for x in [1, 2] if ns if x > 1]", "[9]"));
    CHECK(names_link(space, "[x for x in [1, 2] if not ns]", "[]"));
}

TEST_CASE("the loop variable neither outlives its comprehension nor reaches a property", "[native][list][comprehension]")
{
    CHECK(names_link(property("p", "7"), "[p for p in [1, 2]] + [p]", "[1, 2, 7]"));
    CHECK(names_link(property("p", "5") + property("q", "${p}"), "[p + q for p in [1, 2]]", "[6, 7]"));
    CHECK_FALSE(expanded(property("q", "${p}") + "<link name=\"${[q for p in [1, 2]]}\"/>").has_value());
    CHECK(names_link("", "[[x for x in [x, x + 1]] for x in [1, 2]]", "[[1, 2], [2, 3]]"));
    CHECK(names_link(property("a", "${[1]}") + property("b", "${[2]}"), "[x for x in a] + [x for x in b]", "[1, 2]"));
}

TEST_CASE("a refusal inside a loop is reported once and ends it", "[native][list][comprehension]")
{
    check_errors({{"[1 / x for x in [1, 0]]", "'/'"}, {"[1 / x for x in [0, 0]]", "'/'"}, {"[x for x in 5]", "not an integer"}, {"[x for x in None]", "not a null"}, {"[x for x in True]", "not a boolean"}});
}
