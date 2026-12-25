#include "eval_python_helper_fixture.h"

#include <meios/io/source_stack.h>
#include <meios/io/memory_source.h>
#include <meios/io/source_handle.h>

#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/diagnostic_code.h>
#include <meios/diagnostic/capturing_log_sink.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <utility>
#include <functional>

using helper_probe::declared;
using helper_probe::link_of;
using helper_probe::load;
using helper_probe::refuses;
using helper_probe::renders;

TEST_CASE("xacro.arg yields the argument's text under the python evaluator", "[eval_python][helper]")
{
    CHECK(renders(load(declared("1") + link_of("xacro.arg('p') + '1'")), "11"));
    CHECK(renders(load(declared("A") + link_of("xacro.arg('p')")), "A"));
    CHECK(renders(load(declared("1") + link_of("xacro.arg('p') == '1'")), "True"));
    CHECK(renders(load(declared("2") + link_of("xacro.arg('p') * 2")), "22"));
}

TEST_CASE("xacro.arg refuses an argument with no value and names it under the python evaluator", "[eval_python][helper]")
{
    const helper_probe::loaded undeclared = load(declared("1") + link_of("xacro.arg('nope')"));
    REQUIRE_FALSE(undeclared.out.has_value());
    CHECK(undeclared.out.error().code == meios::diagnostic_code::unresolved_arg);
    CHECK(undeclared.out.error().message.find("'nope'") != std::string::npos);
    CHECK(helper_probe::errors(undeclared) == 1);

    const helper_probe::loaded required = load("<xacro:arg name=\"p\"/>" + link_of("xacro.arg('p')"));
    REQUIRE_FALSE(required.out.has_value());
    CHECK(required.out.error().code == meios::diagnostic_code::unresolved_arg);
}

TEST_CASE("xacro.arg refuses a name that is not text and a call without its argument", "[eval_python][helper]")
{
    CHECK(refuses("xacro.arg(1)"));
    CHECK(refuses("xacro.arg()"));
    CHECK(refuses("xacro.arg"));
}

TEST_CASE("abs_filename joins a relative name with the document's directory under the python evaluator", "[eval_python][helper]")
{
    const std::string joined = (helper_probe::beside() / "x.yaml").generic_string();
    CHECK(renders("xacro.abs_filename('x.yaml')", joined));
    CHECK(renders("abs_filename('x.yaml')", joined));
    const std::string absolute = (helper_probe::beside() / "y.yaml").generic_string();
    CHECK(renders("xacro.abs_filename('" + absolute + "')", absolute));
}

TEST_CASE("abs_filename refuses a package-locating name and a name that is not text under the python evaluator", "[eval_python][helper]")
{
    const helper_probe::loaded located = load(link_of("xacro.abs_filename('package://pkg/x.yaml')"));
    REQUIRE_FALSE(located.out.has_value());
    CHECK(located.out.error().code == meios::diagnostic_code::unsupported_expression);
    CHECK(refuses("abs_filename(1)"));
}

TEST_CASE("abs_filename refuses a relative name in a file served as bytes under the python evaluator", "[eval_python][helper]")
{
    helper_probe::recorder heard;
    meios::log_sink_f sink{std::ref(heard)};
    meios::capturing_log_sink log(sink);
    meios::memory_source layer{log};
    layer.add("p", "asks.xacro", helper_probe::wrapped(link_of("xacro.abs_filename('x.yaml')")));
    meios::source_stack sources;
    sources.push_back(meios::source_handle(std::move(layer)));

    const helper_probe::expansion_result out = helper_probe::expanded("<xacro:include filename=\"package://p/asks.xacro\"/>", sources, log);
    REQUIRE_FALSE(out.has_value());
    CHECK(out.error().code == meios::diagnostic_code::expression_error);
    CHECK(out.error().message.find("served as bytes") != std::string::npos);
}

TEST_CASE("dotify opens a mapping's keys to dotted access at every depth under the python evaluator", "[eval_python][helper]")
{
    CHECK(renders("dotify(dict(a=1)).a", "1"));
    CHECK(renders("xacro.dotify(dict(a=dict(b=2))).a.b", "2"));
    CHECK(renders(load("<xacro:property name=\"d\" value=\"${dotify(dict(a=4))}\"/>" + link_of("d.a")), "4"));
}

TEST_CASE("a mapping dotify did not open keeps refusing dotted access under the python evaluator", "[eval_python][helper]")
{
    CHECK(refuses("dict(a=1).a"));
    CHECK(refuses("dotify(dict(a=1)).b"));
    CHECK(refuses("dotify(1)"));
}

TEST_CASE("a property named xacro shadows the helpers under the python evaluator", "[eval_python][helper]")
{
    CHECK_FALSE(load("<xacro:property name=\"xacro\" value=\"1\"/>" + link_of("xacro.abs_filename('x')")).out.has_value());
}

TEST_CASE("xacro.tokenize splits on commas, semicolons and spaces under the python evaluator", "[eval_python][helper][tokenize]")
{
    CHECK(renders("xacro.tokenize('a, b;c')[2]", "c"));
    CHECK(renders("xacro.tokenize('a b')[1]", "b"));
    CHECK(renders("xacro.tokenize('a,,b')[1]", "b"));
    CHECK(renders("xacro.tokenize(',a,')[0]", "a"));
    CHECK(refuses("xacro.tokenize('')[0]"));
}

TEST_CASE("xacro.tokenize takes a separator set and a keep-empty flag under the python evaluator", "[eval_python][helper][tokenize]")
{
    CHECK(renders("xacro.tokenize('a,,b', skip_empty=False)[1]", ""));
    CHECK(renders("xacro.tokenize('a,,b', ',', False)[2]", "b"));
    CHECK(renders("xacro.tokenize('a-b:c', ':-')[1]", "b"));
    CHECK(renders("xacro.tokenize(s='a-b', sep='-')[1]", "b"));
    CHECK(renders("xacro.tokenize('a1b', 1)[1]", "b"));
    CHECK(renders("xacro.tokenize('a\xc3\xa9" "b', '\xc3\xa9')[1]", "b"));
}

TEST_CASE("xacro.tokenize reads its separators as xacro's character class under the python evaluator", "[eval_python][helper][tokenize]")
{
    CHECK(renders("xacro.tokenize('a-b', 'a-c')[0]", "-"));
    CHECK(renders("xacro.tokenize('a]b', ']')[1]", "b"));
    CHECK(renders("xacro.tokenize('a|b~c', '|~')[2]", "c"));
    CHECK(renders("xacro.tokenize('a.b', '\\\\.')[1]", "b"));
    CHECK(refuses("xacro.tokenize('a-b', '^')[0]"));
    CHECK(refuses("xacro.tokenize('a-b', '')[0]"));
}

TEST_CASE("xacro.tokenize refuses a separator set that would close its class early and a call it cannot bind", "[eval_python][helper][tokenize]")
{
    CHECK(refuses("xacro.tokenize('aaaa', 'x](a+)+[')[0]"));
    CHECK(refuses("xacro.tokenize('a', 'x\\\\')[0]"));
    CHECK(refuses("xacro.tokenize(1)[0]"));
    CHECK(refuses("xacro.tokenize('a', ',', True, 1)[0]"));
    CHECK(refuses("xacro.tokenize('a', x=1)[0]"));
    CHECK(refuses("xacro.tokenize('a', ',', sep=';')[0]"));
    CHECK(refuses("xacro.tokenize()[0]"));
}
