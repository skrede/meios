#include "fake_yaml_parser.h"
#include "xacro_include_tree.h"

#include <meios/xacro.h>

#include <meios/io/source_stack.h>

#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/diagnostic_code.h>

#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <string>
#include <filesystem>
#include <string_view>

namespace
{

using include_tree::expansion_result;

constexpr std::string_view loaded = "<xacro:property name=\"c\" value=\"${xacro.load_yaml('c.yaml')}\"/>";

class one_document final : public meios::text_resource_loader::fetcher
{
public:
    meios::text_resource_result fetch(std::string_view, const std::filesystem::path &) override
    {
        return std::string("a: 1\nl:\n  - 1\n  - 2\nm:\n  k: 2\n");
    }
};

expansion_result expand_body(std::string_view body)
{
    const include_tree::tree held;
    held.write("w.xacro", include_tree::robot("<xacro:property name=\"q\" value=\"7\"/>"));
    const std::filesystem::path document = held.write("top.xacro", include_tree::robot(body));
    meios::eval_scope scope;
    scope.install_text_loader(meios::text_resource_loader{std::make_unique<one_document>()});
    scope.install_yaml_parser(fake::yaml_parser_handle());
    meios::log_sink silent;
    meios::source_stack sources{};
    return meios::expand(include_tree::read_file(document), scope, sources, document, meios::expansion_limits{}, silent);
}

bool refuses_with(std::string_view body, meios::diagnostic_code code, std::string_view phrase)
{
    const expansion_result out = expand_body(body);
    return !out.has_value() && out.error().code == code && out.error().message.find(phrase) != std::string::npos;
}

bool has_no_text_form(std::string_view body)
{
    return refuses_with(body, meios::diagnostic_code::expression_error, "has no text form");
}

bool left_to_python(std::string_view body)
{
    return refuses_with(body, meios::diagnostic_code::unsupported_expression, "use eval-python");
}

bool refuses_without_python(std::string_view body, std::string_view phrase)
{
    const expansion_result out = expand_body(body);
    if(out.has_value() || out.error().code != meios::diagnostic_code::unsupported_expression)
        return false;
    const std::string_view message = out.error().message;
    return message.find(phrase) != std::string_view::npos && message.find("use eval-python") == std::string_view::npos;
}

}

TEST_CASE("an include namespace written as text has no text form", "[xacro][text_form]")
{
    REQUIRE(has_no_text_form("<xacro:include filename=\"w.xacro\" ns=\"n\"/><link name=\"l${n}\"/>"));
}

TEST_CASE("a global namespace written as text has no text form", "[xacro][text_form]")
{
    for(const char *head : {"math", "python", "xacro"})
    {
        DYNAMIC_SECTION(head)
        {
            REQUIRE(has_no_text_form("<link name=\"l${" + std::string(head) + "}\"/>"));
        }
    }
}

TEST_CASE("a function named without a call has no text form", "[xacro][text_form]")
{
    REQUIRE(has_no_text_form("<link name=\"l${sin}\"/>"));
    REQUIRE(has_no_text_form("<link name=\"l${math.sin}\"/>"));
}

TEST_CASE("a property named like a function is read as the property", "[xacro][text_form]")
{
    REQUIRE(include_tree::renders_link(expand_body("<xacro:property name=\"sin\" value=\"1\"/><link name=\"l${sin}\"/>"), "l1"));
}

TEST_CASE("a mapping operation named without a call has no text form", "[xacro][text_form]")
{
    REQUIRE(has_no_text_form(std::string(loaded) + "<link name=\"l${c.items}\"/>"));
}

TEST_CASE("a function the evaluation command binds, read without a call, has no text form", "[xacro][text_form]")
{
    REQUIRE(has_no_text_form("<link name=\"l$(eval env)\"/>"));
    REQUIRE(has_no_text_form("<link name=\"l$(eval sin)\"/>"));
}

TEST_CASE("a bytes literal has no text form", "[xacro][text_form]")
{
    for(const char *literal : {"b'a'", "B'a'", "rb'a'", "bR'a'"})
    {
        DYNAMIC_SECTION(literal)
        {
            REQUIRE(has_no_text_form("<link name=\"l${" + std::string(literal) + "}\"/>"));
        }
    }
}

TEST_CASE("a name spelled like a bytes prefix but not followed by a quote reads as a name", "[xacro][text_form]")
{
    REQUIRE(include_tree::renders_link(expand_body("<xacro:property name=\"b\" value=\"2\"/><link name=\"l${b}\"/>"), "l2"));
}

TEST_CASE("a called mapping view refuses without naming eval-python", "[xacro][text_form]")
{
    for(const char *view : {"values", "items"})
    {
        DYNAMIC_SECTION(view)
        {
            const std::string spelling = "['" + std::string(view) + "']";
            REQUIRE(refuses_without_python(std::string(loaded) + "<link name=\"l${c." + view + "()}\"/>", spelling));
        }
    }
}

TEST_CASE("the keys of a mapping refuse to be text and name the list that has one", "[xacro][text_form]")
{
    REQUIRE(refuses_without_python(std::string(loaded) + "<link name=\"l${c.keys()}\"/>", "write list(...) around it"));
    REQUIRE(include_tree::renders_link(expand_body(std::string(loaded) + "<link name=\"l${list(c.keys())}\"/>"), "l['a', 'l', 'm']"));
}

TEST_CASE("a called mapping operation that is not a view is left to eval-python", "[xacro][text_form]")
{
    REQUIRE(left_to_python(std::string(loaded) + "<link name=\"l${c.get('a')}\"/>"));
}

TEST_CASE("a loaded collection written into text renders as xacro writes it", "[xacro][text_form]")
{
    REQUIRE(include_tree::renders_link(expand_body(std::string(loaded) + "<link name=\"l${c.l}\"/>"), "l[1, 2]"));
    REQUIRE(include_tree::renders_link(expand_body(std::string(loaded) + "<link name=\"l${c.m}\"/>"), "l{'k': 2}"));
}

TEST_CASE("an argument holding a collection is read as its text", "[xacro][text_form]")
{
    REQUIRE(include_tree::renders_link(expand_body("<xacro:arg name=\"a\" default=\"${dict(k=1)}\"/><link name=\"l$(arg a)\"/>"), "l{'k': 1}"));
    REQUIRE(include_tree::renders_link(expand_body("<xacro:arg name=\"a\" default=\"${dict(k=1)}\"/><link name=\"l$(eval a)\"/>"), "l{'k': 1}"));
}
