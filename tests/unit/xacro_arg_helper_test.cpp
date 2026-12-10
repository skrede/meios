#include <meios/xacro.h>

#include <meios/io/source_stack.h>

#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/diagnostic_code.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <filesystem>
#include <string_view>

namespace
{

using expansion_result = meios::expected<meios::expansion, meios::expansion_error>;

std::filesystem::path beside()
{
    return std::filesystem::temp_directory_path() / "meios_arg_helper";
}

expansion_result expanded(meios::eval_scope &scope, std::string_view body, const std::filesystem::path &document, const meios::include_options &includes)
{
    const std::string text = "<robot xmlns:xacro=\"http://www.ros.org/wiki/xacro\" name=\"probe\">" + std::string(body) + "</robot>";
    meios::log_sink silent;
    meios::source_stack sources{};
    return meios::expand(text, scope, sources, document, meios::expansion_limits{}, meios::eval_policy::fail, {}, silent, includes);
}

expansion_result expanded(std::string_view body, const std::filesystem::path &document = beside() / "d.xacro", const meios::include_options &includes = {})
{
    meios::eval_scope scope;
    return expanded(scope, body, document, includes);
}

bool renders_link(const expansion_result &out, std::string_view name)
{
    return out.has_value() && out->document.find("<link name=\"" + std::string(name) + "\"") != std::string::npos;
}

std::string link_of(std::string_view expression)
{
    return "<link name=\"${" + std::string(expression) + "}\"/>";
}

std::string declared(std::string_view fallback)
{
    return "<xacro:arg name=\"p\" default=\"" + std::string(fallback) + "\"/>";
}

}

TEST_CASE("xacro.arg yields the argument's text where the expression reads it", "[xacro][arg][helper]")
{
    CHECK(renders_link(expanded(declared("A") + "<link name=\"${xacro.arg('p')}arm\"/>"), "Aarm"));
    CHECK(renders_link(expanded(declared("1") + link_of("xacro.arg('p') + '1'")), "11"));
    CHECK(renders_link(expanded(declared("1") + link_of("xacro.arg('p') == '1'")), "True"));
    CHECK(renders_link(expanded(declared("2") + link_of("xacro.arg('p') * 2")), "22"));
}

TEST_CASE("xacro.arg reads an argument a caller supplied as text", "[xacro][arg][helper]")
{
    meios::eval_scope scope;
    scope.arguments().set("p", meios::value{ std::string("7") });
    CHECK(renders_link(expanded(scope, declared("1") + link_of("xacro.arg('p') + '0'"), beside() / "d.xacro", {}), "70"));
}

TEST_CASE("xacro.arg refuses an argument with no value and names it", "[xacro][arg][helper]")
{
    const expansion_result undeclared = expanded(declared("1") + link_of("xacro.arg('nope')"));
    REQUIRE_FALSE(undeclared.has_value());
    CHECK(undeclared.error().code == meios::diagnostic_code::unresolved_arg);
    CHECK(undeclared.error().message.find("'nope'") != std::string::npos);

    const expansion_result required = expanded("<xacro:arg name=\"p\"/>" + link_of("xacro.arg('p')"));
    REQUIRE_FALSE(required.has_value());
    CHECK(required.error().code == meios::diagnostic_code::unresolved_arg);
}

TEST_CASE("xacro.arg named without a call has no text form", "[xacro][arg][helper]")
{
    const expansion_result out = expanded(declared("1") + link_of("xacro.arg"));
    REQUIRE_FALSE(out.has_value());
    CHECK(out.error().message.find("has no text form") != std::string::npos);
}

TEST_CASE("abs_filename joins a relative name with the document's directory and opens nothing", "[xacro][arg][helper]")
{
    const std::string joined = (beside() / "x.yaml").generic_string();
    CHECK(renders_link(expanded(link_of("xacro.abs_filename('x.yaml')")), joined));
    CHECK(renders_link(expanded(link_of("abs_filename('x.yaml')")), joined));
    CHECK(renders_link(expanded(link_of("xacro.abs_filename('" + (beside() / "y.yaml").generic_string() + "')")), (beside() / "y.yaml").generic_string()));
}

TEST_CASE("abs_filename in a document read under no name joins with the configured directory", "[xacro][arg][helper]")
{
    meios::include_options includes;
    includes.unnamed_document_directory = beside();
    CHECK(renders_link(expanded(link_of("abs_filename('x.yaml')"), {}, includes), (beside() / "x.yaml").generic_string()));
    CHECK_FALSE(expanded(link_of("abs_filename('x.yaml')"), {}).has_value());
}

TEST_CASE("abs_filename refuses a package-locating name and a name that is not text", "[xacro][arg][helper]")
{
    const expansion_result located = expanded(link_of("xacro.abs_filename('package://pkg/x.yaml')"));
    REQUIRE_FALSE(located.has_value());
    CHECK(located.error().code == meios::diagnostic_code::unsupported_expression);
    CHECK_FALSE(expanded(link_of("abs_filename(1)")).has_value());
}

TEST_CASE("dotify opens a mapping's keys to dotted access at every depth", "[xacro][arg][helper]")
{
    CHECK(renders_link(expanded(link_of("dotify(dict(a=1)).a")), "1"));
    CHECK(renders_link(expanded(link_of("xacro.dotify(dict(a=dict(b=2))).a.b")), "2"));
    CHECK(renders_link(expanded("<xacro:property name=\"d\" value=\"${dotify(dict(a=4))}\"/>" + link_of("d.a")), "4"));
}

TEST_CASE("a mapping dotify did not open keeps refusing dotted access", "[xacro][arg][helper]")
{
    CHECK_FALSE(expanded(link_of("dict(a=1).a")).has_value());
    CHECK_FALSE(expanded(link_of("dotify(dict(a=1)).b")).has_value());
    CHECK_FALSE(expanded(link_of("dotify(1)")).has_value());
}

TEST_CASE("a property named xacro shadows the helpers", "[xacro][arg][helper]")
{
    CHECK_FALSE(expanded("<xacro:property name=\"xacro\" value=\"1\"/>" + link_of("xacro.abs_filename('x')")).has_value());
}
