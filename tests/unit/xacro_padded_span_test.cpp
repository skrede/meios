#include "xacro_arg_fixture.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <string_view>

namespace
{

std::string robot(std::string_view body)
{
    return "<robot name=\"probe\" xmlns:xacro=\"http://www.ros.org/wiki/xacro\">" + std::string(body) + "</robot>";
}

std::string link_named(std::string_view name)
{
    return meios::canonical_xml("<robot name=\"probe\"><link name=\"" + std::string(name) + "\"/></robot>");
}

std::string property_read(std::string_view value, std::string_view read, std::string_view extra = {})
{
    return robot("<xacro:property name=\"p\" value=\"" + std::string(value) + "\"" + std::string(extra) + "/><link name=\"" + std::string(read) + "\"/>");
}

std::string condition(std::string_view value)
{
    return robot("<xacro:if value=\"" + std::string(value) + "\"><link name=\"taken\"/></xacro:if>");
}

}

TEST_CASE("a property holding one span beside spaces binds the spaces as part of its text", "[xacro][subst][exact]")
{
    CHECK(flattened(property_read("  ${'a'}", "[${p}]")) == link_named("[  a]"));
    CHECK(flattened(property_read(" ${1==1}", "[${p}]")) == link_named("[ True]"));
}

TEST_CASE("an eager property holding one span beside spaces keeps the spaces", "[xacro][subst][exact]")
{
    CHECK(flattened(property_read("  ${'a'}", "[${p}]", " lazy_eval=\"false\"")) == link_named("[  a]"));
}

TEST_CASE("a macro argument holding one span beside spaces keeps the spaces", "[xacro][subst][exact]")
{
    const std::string macro = "<xacro:macro name=\"m\" params=\"q\"><link name=\"[${q}]\"/></xacro:macro>";
    CHECK(flattened(robot(macro + "<xacro:m q=\"  ${'a'}\"/>")) == link_named("[  a]"));
}

TEST_CASE("an argument default holding one span beside spaces keeps the spaces", "[xacro][subst][exact]")
{
    CHECK(flattened(robot("<xacro:arg name=\"q\" default=\"  ${'a'}\"/><link name=\"[$(arg q)]\"/>")) == link_named("[  a]"));
}

TEST_CASE("a padded span yielding a number still binds a number", "[xacro][subst][exact]")
{
    CHECK(flattened(property_read("  ${1}", "${p}|${p+1}")) == link_named("1|2"));
    CHECK(flattened(property_read("${1}  ", "${p}|${p+1}")) == link_named("1|2"));
}

TEST_CASE("a condition reads a padded span by what it yields", "[xacro][subst][exact]")
{
    CHECK(flattened(condition(" ${1==1} ")) == link_named("taken"));
}

TEST_CASE("a padded condition counts its padding in a nested refusal's offset", "[xacro][subst][exact]")
{
    recorder log;
    const expansion_result refused = run(condition("  ${&quot;${x&quot;}"), log);
    REQUIRE_FALSE(refused.has_value());
    CHECK(refused.error().code == meios::diagnostic_code::unterminated_substitution);
    INFO("message " << refused.error().message);
    const std::string located = "unterminated ${ substitution span at offset 5";
    CHECK(refused.error().message.starts_with(located));
    CHECK((refused.error().message.size() == located.size() || refused.error().message[located.size()] == ' '));
}

TEST_CASE("a padded boolean spelled without a span refuses as a condition", "[xacro][subst][exact]")
{
    recorder log;
    const expansion_result refused = run(condition(" true "), log);
    REQUIRE_FALSE(refused.has_value());
    CHECK(refused.error().code == meios::diagnostic_code::xacro_structural_error);
    CHECK(refused.error().message == "xacro:if value=\" true \" evaluates to \" true \", which is not a boolean");
}
