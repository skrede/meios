#include "xacro_arg_fixture.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <fstream>
#include <sstream>
#include <utility>
#include <filesystem>
#include <string_view>

namespace
{

std::string probe(std::string_view fixture)
{
    std::ifstream in(std::filesystem::path{MEIOS_XACRO_PROBE_DIR} / (std::string(fixture) + ".xacro"), std::ios::binary);
    REQUIRE(in);
    std::ostringstream text;
    text << in.rdbuf();
    return text.str();
}

std::string document_of(std::string_view body)
{
    return "<robot xmlns:xacro=\"http://wiki.ros.org/xacro\" name=\"probe\">" + std::string(body) + "</robot>";
}

std::string single_link(std::string_view name)
{
    return meios::canonical_xml("<robot name=\"probe\"><link name=\"" + std::string(name) + "\"/></robot>");
}

std::string flattened_with_argument(std::string_view text, std::string_view body)
{
    meios::source_stack sources;
    meios::eval_scope scope;
    scope.arguments().set("a", meios::value{std::string(text)});
    recorder log;
    meios::log_sink_f sink{std::ref(log)};
    const expansion_result out = meios::expand(document_of(body), scope, sources, "doc.xacro", meios::expansion_limits{}, sink);
    REQUIRE(out.has_value());
    return meios::canonical_xml(out->document);
}

meios::expansion_error refusal(std::string_view source)
{
    recorder log;
    const expansion_result out = run(source, log);
    REQUIRE_FALSE(out.has_value());
    return out.error();
}

}

TEST_CASE("the evaluation command reads an argument holding text as a string", "[xacro][eval_command]")
{
    REQUIRE(flattened(probe("eval_string_argument")) == single_link("Aarm"));
}

TEST_CASE("the evaluation command compares an argument holding text inside a conditional", "[xacro][eval_command]")
{
    REQUIRE(flattened(probe("eval_string_condition")) == single_link("yes_x"));
}

TEST_CASE("the evaluation command reads the argument where a property shares its name", "[xacro][eval_command]")
{
    REQUIRE(flattened(probe("eval_reads_argument_over_property")) == single_link("4"));
}

TEST_CASE("the evaluation command types an argument from its text before evaluating it", "[xacro][eval_command]")
{
    REQUIRE(flattened(probe("eval_argument_typing")) == single_link("1.5_True_1e3_1000_8"));
}

TEST_CASE("the evaluation command resolves the built-in names before an argument", "[xacro][eval_command]")
{
    REQUIRE(flattened(probe("eval_shadowed_names")) == single_link("2.718281828459045_True_L_6.283185307179586"));
}

TEST_CASE("the evaluation command reads no property, and its refusal names no argument command", "[xacro][eval_command]")
{
    const meios::expansion_error error = refusal(probe("eval_reads_no_property"));
    REQUIRE(error.code == meios::diagnostic_code::undefined_property);
    CHECK(error.message.find("$(arg") == std::string::npos);
}

TEST_CASE("a substitution nested inside the evaluation command refuses as unterminated", "[xacro][eval_command]")
{
    REQUIRE(refusal(probe("eval_nested_command")).code == meios::diagnostic_code::unterminated_substitution);
}

TEST_CASE("the evaluation command ends at its first closing parenthesis", "[xacro][eval_command]")
{
    REQUIRE(refusal(probe("eval_parenthesis_ends_command")).code == meios::diagnostic_code::expression_error);
    REQUIRE(flattened(document_of(R"XML(<xacro:arg name="p" default="A"/><link name="$(eval '(' + p)"/>)XML")) == single_link("(A"));
}

TEST_CASE("the evaluation command reads an argument's real beyond the double range as infinity", "[xacro][eval_command]")
{
    CHECK(flattened(document_of(R"XML(<xacro:arg name="q" default="1.0e400"/><link name="$(eval q + 1)"/>)XML")) == single_link("inf"));
}

TEST_CASE("the evaluation command reads an argument's integer wider than 64 bits", "[xacro][eval_command]")
{
    const std::string q = R"XML(<xacro:arg name="q" default="99999999999999999999"/>)XML";
    CHECK(flattened(document_of(q + R"XML(<link name="$(eval q)"/>)XML")) == single_link("99999999999999999999"));
    CHECK(flattened(document_of(q + R"XML(<link name="$(eval q + 1)"/>)XML")) == single_link("100000000000000000000"));
    CHECK(flattened(document_of(q + R"XML(<link name="$(eval q &gt; 0)"/>)XML")) == single_link("True"));
}

TEST_CASE("an argument the evaluation command does not read is never converted", "[xacro][eval_command]")
{
    REQUIRE(flattened(document_of(R"XML(<xacro:arg name="q" default="99999999999999999999"/><link name="$(eval 1 + 1)"/>)XML")) == single_link("2"));
}

TEST_CASE("the evaluation command reads an argument's Unicode decimal digits and spaces as a number, and keeps a superscript digit as text", "[xacro][eval_command]")
{
    REQUIRE(flattened(probe("eval_unicode_digits")) == single_link("13_1.5_8_²"));
}

TEST_CASE("the evaluation command refuses a body holding a double underscore", "[xacro][eval_command]")
{
    const meios::expansion_error error = refusal(probe("eval_double_underscore"));
    REQUIRE(error.code == meios::diagnostic_code::expression_error);
    REQUIRE(error.message.find("__") != std::string::npos);
}

TEST_CASE("the evaluation command reads an argument holding a separator character as text", "[xacro][eval_command]")
{
    CHECK(flattened_with_argument("\x1c" "1", R"XML(<link name="$(eval a == 1)"/>)XML") == single_link("False"));
    CHECK(flattened_with_argument("\x1f" "2.5", R"XML(<link name="$(eval a == 2.5)"/>)XML") == single_link("False"));
    CHECK(flattened_with_argument(" 1 ", R"XML(<link name="$(eval a + 1)"/>)XML") == single_link("2"));
}

TEST_CASE("the evaluation command binds every mathematical constant", "[xacro][eval_command]")
{
    CHECK(flattened(document_of(R"XML(<link name="$(eval inf)_$(eval nan)_$(eval e)_$(eval tau)"/>)XML")) == single_link("inf_nan_2.718281828459045_6.283185307179586"));
    CHECK(flattened(document_of(R"XML(<link name="$(eval -inf)_$(eval 1 / inf)"/>)XML")) == single_link("-inf_0.0"));
}

TEST_CASE("the evaluation command binds neither the math nor the python namespace", "[xacro][eval_command]")
{
    CHECK(refusal(document_of(R"XML(<link name="$(eval math.pi)"/>)XML")).code == meios::diagnostic_code::expression_error);
    CHECK(refusal(document_of(R"XML(<link name="$(eval python.min)"/>)XML")).message.find("'python' namespace") != std::string::npos);
}

TEST_CASE("the evaluation command refuses a literal the built-in evaluator does not read with the expression's own message", "[xacro][eval_command]")
{
    constexpr std::string_view argument = R"XML(<xacro:arg name="b" default="x"/>)XML";
    const std::pair<std::string_view, std::string_view> literals[] = {
        {"r'a' + b", "the raw string literal r'a' is not read by the built-in evaluator"},
        {"'''a''' + b", "the triple-quoted string literal '''a''' is not read by the built-in evaluator"},
        {"'a\\x41' + b", "unsupported expression at ''a\\x41' + b'"},
    };
    for(const auto &[body, message] : literals)
    {
        const meios::expansion_error refused = refusal(document_of(std::string(argument) + "<link name=\"$(eval " + std::string(body) + ")\"/>"));
        CHECK(refused.code == meios::diagnostic_code::unsupported_expression);
        CHECK(refused.message.find(message) != std::string::npos);
        CHECK(refused.message.find("use eval-python") != std::string::npos);
    }
}

TEST_CASE("the evaluation command checks the names beside an operator in an arm not taken", "[xacro][eval_command]")
{
    for(const std::string_view tail : {"1 | math.pi", "1 + math.pi", "~math.pi", "-math.pi", "1 | xacro.x", "1 ^ python.x", "1 | arg", "1 + arg"})
    {
        INFO("tail: " << tail);
        CHECK(refusal(document_of("<link name=\"$(eval 2 if True else " + std::string(tail) + ")\"/>")).code
              == meios::diagnostic_code::expression_error);
    }
    CHECK(flattened(document_of("<link name=\"$(eval 2 if True else 1 | undefined_x)\"/>")) == single_link("2"));
}
