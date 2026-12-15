#include "list_probe.h"
#include "ceiling_probe.h"

#include <meios/xacro.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <cstddef>
#include <string_view>

using lists::check_errors;
using lists::check_renders;
using lists::check_exhausts;
using lists::check_unsupported;

TEST_CASE("len counts characters, elements and entries", "[native][builtin]")
{
    check_renders({{"len('é日')", "2"},
                   {"len('')", "0"},
                   {"len([])", "0"},
                   {"len([1, [2, 3]])", "2"},
                   {"len(dict(a=1))", "1"},
                   {"len(kit)", "3"},
                   {"len(loaded)", "2"},
                   {"len([1],)", "1"},
                   {"len('a') + len('b') == 2", "True"},
                   {"len(xs) ** 2", "16"},
                   {"'%d (%s)' % (len(xs), xs)", "4 ([1, 2, 3, 4])"},
                   {"not len('')", "True"}});
    check_errors({{"len()", "len needs an argument"},
                  {"len('a', 'b')", "at most 1 argument"},
                  {"len(obj='a')", "by position, not as 'obj'"},
                  {"len(1)", "not an integer"},
                  {"len(10**30)", "not an integer"},
                  {"len(1.5)", "not a real"},
                  {"len(True)", "not a boolean"},
                  {"len(None)", "not a null"}});
}

TEST_CASE("str writes a value as the text it has in a document", "[native][builtin]")
{
    check_renders({{"str()", ""},
                   {"str(1.0)", "1.0"},
                   {"str(1e16)", "1e+16"},
                   {"str(10**30)", "1000000000000000000000000000000"},
                   {"str(None)", "None"},
                   {"str(True)", "True"},
                   {"str('é')", "é"},
                   {"str([1, 'a'])", "[1, 'a']"},
                   {"str(dict(a=None))", "{'a': None}"},
                   {"str(object='a')", "a"},
                   {"str([1, 'a']) == \"[1, 'a']\"", "True"},
                   {"'1' in str(1)", "True"},
                   {"'a' + str(1) * 2", "a11"},
                   {"not str()", "True"}});
    check_errors({{"str(1, 2)", "at most 1 argument"}, {"str(foo=1)", "no parameter 'foo'"}, {"str(1, object=2)", "twice"}});
    check_unsupported({{"str(['é'])", "str of a sequence holding a string with a non-ASCII character"}});
}

TEST_CASE("list gives the characters, the elements or the keys of its argument", "[native][builtin]")
{
    check_renders({{"list()", "[]"},
                   {"list('ab')", "['a', 'b']"},
                   {"list('é日')[1]", "日"},
                   {"list('')", "[]"},
                   {"list(dict(b=1, a=2))", "['b', 'a']"},
                   {"list(kit)", "['b', 'keys', 3]"},
                   {"list([1, [2]])", "[1, [2]]"},
                   {"list(xs)[:-1]", "[1, 2, 3]"},
                   {"list('ab') + ['c']", "['a', 'b', 'c']"},
                   {"list('ab') == ['a', 'b']", "True"},
                   {"'a' in list('ab')", "True"},
                   {"list(loaded)[0].b", "1"}});
    check_errors({{"list(1)", "not an integer"},
                  {"list(None)", "not a null"},
                  {"list(iterable=[1])", "by position, not as 'iterable'"},
                  {"list([1], [2])", "at most 1 argument"}});
}

TEST_CASE("a name bound in scope hides the function and is not evaluated by the call", "[native][builtin]")
{
    const std::string bound = "<xacro:property name=\"len\" value=\"4\"/><xacro:property name=\"str\" value=\"5\"/><xacro:property name=\"list\" value=\"${1/0}\"/>";
    const auto document     = [&bound](std::string_view expression) {
        return "<robot name=\"r\" xmlns:xacro=\"http://www.ros.org/wiki/xacro\">" + bound + "<link name=\"${" + std::string(expression) + "}\"/></robot>";
    };

    CHECK(ceiling::load(document("len + str")).rendered);
    for(std::string_view call : {"len('a')", "str(1)", "list('a')"})
    {
        INFO("expression: " << call);
        const ceiling::loaded out = ceiling::load(document(call));
        CHECK_FALSE(out.rendered);
        CHECK(out.refused == meios::diagnostic_code::expression_error);
        CHECK(out.errors == 1);
    }
}

TEST_CASE("every other function and the python spellings keep refusing by name", "[native][builtin]")
{
    check_unsupported({{"python.len('a')", "len"},
                       {"python.str(1)", "str"},
                       {"python.list('ab')", "list"},
                       {"set()", "'set()'"},
                       {"tuple(1)", "'tuple()'"},
                       {"sorted([1])", "'sorted'"},
                       {"range(3)", "'range'"},
                       {"int('1')", "'int'"}});
}

TEST_CASE("the functions are held by the ceilings before they build", "[native][builtin][ceilings]")
{
    check_exhausts("list('x' * 100001)", {}, "collection element");
    check_exhausts("list(s)", lists::at_most_elements(99), "collection element");
    check_exhausts("list(xs)", lists::at_most_elements(3), "collection element");
    check_exhausts("list(dict(a=1))", lists::at_most_elements(1), "collection element");
    check_exhausts("list([s, s])", lists::at_most_bytes(399), "byte");
    check_exhausts("str(s)", lists::at_most_bytes(99), "byte");
    check_exhausts("len(s * 1000)", meios::evaluator_limits{0, 0, 0, 0, 90}, "evaluation step");
}
