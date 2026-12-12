#include "eval_python_fixture.h"

#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <string>
#include <string_view>

namespace
{

outcome expand_body(std::string_view body)
{
    const auto handle = std::make_shared<meios::evaluator_handle>(meios::python_evaluator{});
    return run(std::string(header) + std::string(body) + "</robot>", meios::eval_policy::fail, handle);
}

bool holds_no_control_byte(std::string_view text)
{
    for(char one : text)
        if(static_cast<unsigned char>(one) < 0x09)
            return false;
    return true;
}

void refuses_naming(std::string_view body, std::string_view point)
{
    INFO(body);
    const outcome resolved = expand_body(body);
    REQUIRE_FALSE(resolved.expanded.has_value());
    CHECK(resolved.expanded.error().code == meios::diagnostic_code::xacro_structural_error);
    CHECK(resolved.expanded.error().message.find(point) != std::string::npos);
    CHECK(holds_no_control_byte(resolved.expanded.error().message));
}

bool renders(std::string_view body, std::string_view span)
{
    INFO(body);
    const outcome resolved = expand_body(body);
    REQUIRE(resolved.expanded.has_value());
    INFO(resolved.expanded->document);
    CHECK(holds_no_control_byte(resolved.expanded->document));
    return leaves(resolved, span);
}

}

TEST_CASE("a forbidden character an evaluation writes refuses under eval-python", "[eval_python][forbidden_output]")
{
    refuses_naming(R"(<link name="l${'%c' % 0}x"/>)", "U+0000");
    refuses_naming(R"(<link name="l${'%c' % 5}x"/>)", "U+0005");
    refuses_naming(R"(<link name="l${'%c' % 31}x"/>)", "U+001F");
    refuses_naming(R"(<link name="l${'%c' % 65534}x"/>)", "U+FFFE");
}

TEST_CASE("a container-marker code point is still erased under eval-python", "[eval_python][forbidden_output]")
{
    CHECK(renders(R"(<link name="l${'%c' % 1}x"/>)", "<link name=\"lx\""));
    CHECK(renders(R"(<link name="l${'%c' % 3}x"/>)", "<link name=\"lNonex\""));
}

TEST_CASE("text joining two container properties still renders under eval-python", "[eval_python][forbidden_output]")
{
    const std::string joined = R"(<xacro:property name="a" value="${[1]}"/><xacro:property name="b" value="${[2]}"/>)"
                               R"(<xacro:property name="ab" value="${a}${b}"/><link name="m${ab + 'x'}"/>)";
    CHECK(renders(joined, "<link name=\"m[1][2]x\""));
    CHECK(renders(R"(<xacro:property name="p" value="${'%c' % 0}"/><link name="l${p != ''}"/>)", "<link name=\"lTrue\""));
}
