#include "list_probe.h"
#include "ceiling_probe.h"

#include <meios/xacro.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <utility>
#include <string_view>

using lists::check_errors;
using lists::check_renders;
using lists::check_exhausts;
using lists::check_unsupported;

TEST_CASE("a keys view counts, lists and tests the keys of a mapping in stored order", "[native][keys]")
{
    check_renders({{"list(dict(b=1, a=2).keys())", "['b', 'a']"},
                   {"list(kit.keys())", "['b', 'keys', 3]"},
                   {"len(dict(a=1, b=2).keys())", "2"},
                   {"len(kit.keys())", "3"},
                   {"list(dict().keys())", "[]"},
                   {"'a' in dict(a=1).keys()", "True"},
                   {"'z' not in dict(a=1).keys()", "True"},
                   {"3.0 in kit.keys()", "True"},
                   {"'3' in kit.keys()", "False"},
                   {"None in kit.keys()", "False"},
                   {"list(kit.keys())[0]", "b"},
                   {"list(dict(a=1).keys()) == ['a']", "True"},
                   {"len([dict(a=1).keys()][0])", "1"}});
}

TEST_CASE("a keys view is true when the mapping holds a key", "[native][keys]")
{
    check_renders({{"1 if dict(a=1).keys() else 2", "1"},
                   {"not dict().keys()", "True"},
                   {"dict().keys() is None", "False"},
                   {"kit.keys() is not None", "True"},
                   {"3 if dict(a=1).keys() and kit.keys() else 4", "3"}});
}

TEST_CASE("a keys view has no text at any depth", "[native][keys]")
{
    for(std::string_view form : {"dict(a=1).keys()", "kit.keys()", "str(kit.keys())", "'%s' % kit.keys()", "'%r' % kit.keys()", "[1, kit.keys()]", "dict(a=[kit.keys()])"})
    {
        INFO("expression: " << form);
        const ceiling::resolved loud = lists::resolve(form);
        CHECK_FALSE(loud.survived);
        REQUIRE(loud.messages.size() == 1);
        CHECK(loud.messages.front().find("keys()") != std::string::npos);
        CHECK(loud.messages.front().find("write list(...) around it") != std::string::npos);
        CHECK(loud.messages.front().find("eval-python") == std::string::npos);
        CHECK(lists::resolve(form, meios::eval_policy::skip).text == "${" + std::string(form) + "}");
    }
}

TEST_CASE("a keys view is never read as a list", "[native][keys]")
{
    check_errors({{"kit.keys()[0]", "the result of keys() cannot be subscripted"},
                  {"kit.keys()['b']", "the result of keys() cannot be subscripted"},
                  {"kit.keys()[:1]", "the result of keys() cannot be sliced"},
                  {"kit.keys() + ['a']", "not with the result of keys()"},
                  {"['a'] + kit.keys()", "not with the result of keys()"},
                  {"kit.keys() + kit.keys()", "not with the result of keys()"},
                  {"1 + kit.keys()", "not with the result of keys()"},
                  {"kit.keys() + 'a'", "not with the result of keys()"},
                  {"kit.keys() * 2", "the result of keys() is not a list"},
                  {"2 * kit.keys()", "the result of keys() is not a list"},
                  {"'x' * kit.keys()", "not by the result of keys()"},
                  {"kit.keys() - 1", "the result of keys()"},
                  {"-kit.keys()", "the result of keys()"},
                  {"kit.keys() / 2", "the result of keys()"},
                  {"max(kit.keys(), 1)", "the result of keys()"},
                  {"kit.keys().b", "the result of keys() has no member 'b'"},
                  {"kit.keys().keys()", "the result of keys() has no member 'keys'"},
                  {"kit.keys(1)", "keys() takes no argument"}});
}

TEST_CASE("a format string takes a keys view only as a value it cannot write", "[native][keys]")
{
    check_errors({{"'abc' % kit.keys()", "no conversion for the result of keys()"},
                  {"'%d' % kit.keys()", "not the result of keys()"},
                  {"'%f' % kit.keys()", "not the result of keys()"},
                  {"'%c' % kit.keys()", "not the result of keys()"},
                  {"'%*d' % (kit.keys(), 1)", "not the result of keys()"},
                  {"'%(b)s' % kit.keys()", "not the result of keys()"}});
}

TEST_CASE("an equality test that meets a keys view refuses by name", "[native][keys]")
{
    for(std::string_view form : {"kit.keys() == kit.keys()", "dict(a=1).keys() != ['a']", "['a'] == dict(a=1).keys()", "kit.keys() == None", "[kit.keys()] == [['a']]", "kit.keys() in [['a']]"})
        check_unsupported({{form, "comparing the result of keys() for equality"}});
}

TEST_CASE("an order or a difference refuses as Python does, and by name where Python answers a set", "[native][keys]")
{
    check_errors({{"kit.keys() < 1", "no order between the result of keys() and an integer"},
                  {"['a'] < kit.keys()", "no order between a sequence and the result of keys()"},
                  {"kit.keys() >= None", "no order between the result of keys() and a null"},
                  {"kit.keys() & 1", "'&' takes the result of keys() beside a collection, not beside an integer"},
                  {"None | kit.keys()", "'|' takes the result of keys() beside a collection, not beside a null"}});
    check_unsupported({{"kit.keys() < kit.keys()", "the order of two results of keys()"},
                       {"kit.keys() - ['a']", "makes a set"},
                       {"'a' - kit.keys()", "makes a set"},
                       {"kit.keys() & ['b']", "'&' beside the result of keys() makes a set"},
                       {"'a' | kit.keys()", "'|' beside the result of keys() makes a set"},
                       {"kit.keys() ^ kit.keys()", "'^' beside the result of keys() makes a set"},
                       {"kit.keys().isdisjoint([1])", "'isdisjoint'"},
                       {"kit.keys().mapping", "'mapping'"}});
}

TEST_CASE("membership in a keys view refuses a container, and a chain of comparisons", "[native][keys]")
{
    check_errors({{"[1] in kit.keys()", "a sequence is not a key here"},
                  {"dict() in kit.keys()", "a mapping is not a key here"},
                  {"kit.keys() in kit.keys()", "the result of keys() is not a key here"},
                  {"kit.keys() in dict(a=1)", "the result of keys() is not a key here"},
                  {"kit.keys() in 'abc'", "not the result of keys()"}});
    check_unsupported({{"1 == 1 in kit.keys()", "chain of comparisons"}, {"'b' == 'b' in dict(b=1).keys()", "chain of comparisons"}});
    check_renders({{"(1 == 1) in dict(a=1).keys()", "False"}});
}

TEST_CASE("min and max over a keys view refuse by name", "[native][keys]")
{
    check_unsupported({{"max(dict(a=1, b=2).keys())", "max() over the elements of the result of keys()"},
                       {"min(kit.keys())", "min() over the elements of the result of keys()"},
                       {"max(list(dict(a=1).keys()))", "max() over the elements of a sequence"}});
}

TEST_CASE("the other mapping operations and the spellings without a call keep their answers", "[native][keys]")
{
    check_renders({{"kit['keys']", "5"}});
    check_errors({{"kit.keys", "a mapping operation"}});
    const std::pair<std::string_view, std::string_view> refused[] = {
        {"kit.values()", "'values' names a mapping operation"}, {"kit.items()", "'items' names a mapping operation"}, {"dict(a=1).values()", "'.values'"}, {"dict(a=1).keys", "'.keys'"}};
    for(const auto &[form, part] : refused)
    {
        INFO("expression: " << form);
        const ceiling::resolved out = lists::resolve(form);
        REQUIRE(out.messages.size() == 1);
        CHECK(out.messages.front().find(part) != std::string::npos);
        CHECK(lists::resolve(form, meios::eval_policy::skip).text == "${" + std::string(form) + "}");
    }
}

TEST_CASE("dotify keeps a keys view a view", "[native][keys]")
{
    check_errors({{"xacro.dotify(dict(a=dict(b=1).keys())).a[0]", "the result of keys() cannot be subscripted"}});
    check_renders({{"list(xacro.dotify(dict(a=dict(b=1).keys())).a)", "['b']"}});
}

TEST_CASE("the keys of a view are charged as elements with their bytes", "[native][keys][ceilings]")
{
    CHECK(lists::resolve("len(kit.keys())", meios::eval_policy::fail, lists::at_most_elements(3)).text == "3");
    check_exhausts("len(kit.keys())", lists::at_most_elements(2), "collection element");
    check_exhausts("len(kit.keys())", lists::at_most_bytes(4), "byte");
}

TEST_CASE("a keys view is told apart from a list of the same keys", "[native][keys][value]")
{
    const std::vector<meios::value> keys{meios::value{std::string("a")}};
    const meios::value view = meios::value::make_keys_view(keys);

    CHECK(view.kind() == meios::value_kind::sequence);
    CHECK(view.is_keys_view());
    CHECK(view.with_yaml_origin().is_keys_view());
    CHECK(view == meios::value::make_keys_view(keys));
    CHECK_FALSE(view == meios::value::make_sequence(keys));
    CHECK_FALSE(meios::value::make_sequence(keys).is_keys_view());
}
