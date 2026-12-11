#include <meios/xacro.h>

#include <meios/io/source_stack.h>

#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/diagnostic_code.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <string_view>

namespace
{

struct reading
{
    bool refused;
    meios::diagnostic_code code;
    std::string text;
};

constexpr std::string_view line_break = "a line break outside brackets";

reading read_link(std::string_view name)
{
    meios::log_sink silent;
    meios::source_stack sources{};
    meios::eval_scope scope;
    const std::string text = R"(<robot name="r" xmlns:xacro="http://www.ros.org/wiki/xacro"><xacro:property name="p" value="7"/>)"
                             "<link name=\"" + std::string(name) + "\"/></robot>";
    const auto out = meios::expand(text, scope, sources, "inline.xacro", meios::expansion_limits{}, silent);
    if(out.has_value())
        return reading{false, meios::diagnostic_code::unspecified, out->document};
    return reading{true, out.error().code, out.error().message};
}

bool renders(const reading &got, std::string_view name)
{
    return !got.refused && got.text.find("name=\"" + std::string(name) + "\"") != std::string::npos;
}

bool refuses_holding(const reading &got, std::string_view fragment)
{
    return got.refused && got.code == meios::diagnostic_code::expression_error
        && got.text.find(fragment) != std::string::npos;
}

}

TEST_CASE("a line break outside brackets between two tokens refuses", "[native][expression][line_break]")
{
    for(const std::string_view name : {"l${1&#10; + 2}", "l${1&#10;+ 2}", "l${1&#13;+ 2}", "l${1&#13;&#10;+ 2}",
                                       "l${1 if True&#10; else 2}", "l${(1) &#10;+ 2}"})
    {
        const reading got = read_link(name);
        INFO(name << " -> " << got.text);
        CHECK(refuses_holding(got, line_break));
    }
}

TEST_CASE("a line break that ends a comment outside brackets refuses before the next token", "[native][expression][line_break]")
{
    for(const std::string_view name : {"l${1 # c&#10; + 2}", "l${1 # c&#13;+ 2}"})
    {
        const reading got = read_link(name);
        INFO(name << " -> " << got.text);
        CHECK(refuses_holding(got, line_break));
    }
}

TEST_CASE("a line break inside brackets or only at either end of an expression still reads", "[native][expression][line_break]")
{
    CHECK(renders(read_link("l${(1&#10; + 2)}"), "l3"));
    CHECK(renders(read_link("l${(1 # c&#10; + 2)}"), "l3"));
    CHECK(renders(read_link("l${(1&#13;+ 2)}"), "l3"));
    CHECK(renders(read_link("l${1&#10;# c}"), "l1"));
    CHECK(renders(read_link("l${1 # c&#10;}"), "l1"));
    CHECK(renders(read_link("l${&#10;p&#10;}"), "l7"));
}

TEST_CASE("the evaluation command refuses a line break outside brackets", "[native][expression][line_break]")
{
    const reading got = read_link("l$(eval 1&#10;+ 2)");
    INFO(got.text);
    CHECK(refuses_holding(got, line_break));
    CHECK(renders(read_link("l$(eval 1 + 2&#10;)"), "l3"));
}

TEST_CASE("a raw line break inside a string literal leaves the literal unterminated", "[native][expression][line_break]")
{
    for(const std::string_view name : {"l${'a&#10;b'}", "l${&quot;a&#13;b&quot;}", "l${('a&#10;b')}"})
    {
        const reading got = read_link(name);
        INFO(name << " -> " << got.text);
        CHECK(refuses_holding(got, "unterminated string"));
        CHECK(got.text.find('b') == std::string::npos);
    }
}

TEST_CASE("a literal without a line break reads as before", "[native][expression][line_break]")
{
    CHECK(renders(read_link("l${'a' + 'b'}"), "lab"));
    CHECK(renders(read_link("l${'a#b'}"), "la#b"));
    const reading escaped = read_link("l${'a\\b'}");
    CHECK(escaped.refused);
    CHECK(escaped.code == meios::diagnostic_code::unsupported_expression);
    CHECK(escaped.text.find("use eval-python") != std::string::npos);
}
