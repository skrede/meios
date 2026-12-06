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

std::string property_read(std::string_view value)
{
    return robot("<xacro:property name=\"p\" value=\"" + std::string(value) + "\"/><link name=\"${p}\"/>");
}

std::string macro_argument(std::string_view value)
{
    return robot("<xacro:macro name=\"m\" params=\"a\"><link name=\"${a}\"/></xacro:macro><xacro:m a=\"" + std::string(value) + "\"/>");
}

// A property read appends where it was defined and read, so the offset is matched as a whole word.
bool names_offset(const std::string &message, std::string_view offset)
{
    const std::string located = "unterminated ${ substitution span at offset " + std::string(offset);
    return message.starts_with(located) && (message.size() == located.size() || message[located.size()] == ' ');
}

void require_unterminated_at(const std::string &document, std::string_view offset)
{
    recorder log;
    const expansion_result refused = run(document, log);
    REQUIRE_FALSE(refused.has_value());
    CHECK(refused.error().code == meios::diagnostic_code::unterminated_substitution);
    INFO("message " << refused.error().message);
    CHECK(names_offset(refused.error().message, offset));
}

}

TEST_CASE("a property holding one span reports a nested unterminated span at its offset into the value", "[xacro][subst][exact]")
{
    require_unterminated_at(property_read("${&quot;${x&quot;}"), "3");
}

TEST_CASE("a property holding one span after leading spaces counts the spaces in the nested offset", "[xacro][subst][exact]")
{
    require_unterminated_at(property_read("  ${&quot;${x&quot;}"), "5");
}

TEST_CASE("a macro argument holding one span reports a nested unterminated span at its offset into the value", "[xacro][subst][exact]")
{
    require_unterminated_at(macro_argument("${&quot;${x&quot;}"), "3");
}

TEST_CASE("a plain attribute holding one span reports a nested unterminated span at its offset into the value", "[xacro][subst][exact]")
{
    require_unterminated_at(robot("<link name=\"${&quot;${x&quot;}\"/>"), "3");
}

TEST_CASE("a property holding one closed span binds the span's value", "[xacro][subst][exact]")
{
    REQUIRE(flattened(property_read("${&apos;a&apos;}")) == meios::canonical_xml("<robot name=\"probe\"><link name=\"a\"/></robot>"));
}
