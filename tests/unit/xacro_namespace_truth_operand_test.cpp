#include "xacro_include_tree.h"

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

using include_tree::expansion_result;

// n binds a property and z nothing; o holds an i binding only a macro, q an i binding a property.
class spaces
{
public:
    spaces()
            : m_held()
    {
        m_held.write("w.xacro", include_tree::robot("<xacro:property name=\"w\" value=\"7\"/>"));
        m_held.write("m.xacro", include_tree::robot("<xacro:macro name=\"mm\"><link name=\"mm\"/></xacro:macro>"));
        m_held.write("o.xacro", include_tree::robot("<xacro:include filename=\"m.xacro\" ns=\"i\"/>"));
        m_held.write("p.xacro", include_tree::robot("<xacro:include filename=\"w.xacro\" ns=\"i\"/>"));
    }

    expansion_result expand(std::string_view body) const
    {
        const std::string text = "<xacro:include filename=\"w.xacro\" ns=\"n\"/><xacro:include filename=\"m.xacro\" ns=\"z\"/>"
                                 "<xacro:include filename=\"o.xacro\" ns=\"o\"/><xacro:include filename=\"p.xacro\" ns=\"q\"/>"
                               + std::string(body);
        const std::filesystem::path document = m_held.write("top.xacro", include_tree::robot(text));
        meios::eval_scope scope;
        meios::log_sink silent;
        meios::source_stack sources{};
        return meios::expand(include_tree::read_file(document), scope, sources, document, meios::expansion_limits{}, silent);
    }

    bool renders(std::string_view name, std::string_view expected) const
    {
        return include_tree::renders_link(expand("<link name=\"" + std::string(name) + "\"/>"), expected);
    }

    expansion_result refused(std::string_view name) const
    {
        const expansion_result out = expand("<link name=\"" + std::string(name) + "\"/>");
        REQUIRE(!out.has_value());
        return out;
    }

private:
    include_tree::tree m_held;
};

std::string guarded(std::string_view tag, std::string_view condition)
{
    return "<xacro:" + std::string(tag) + " value=\"" + std::string(condition) + "\"><link name=\"t\"/></xacro:" + std::string(tag)
         + "><link name=\"f\"/>";
}

bool takes_branch(const expansion_result &out)
{
    return include_tree::renders_link(out, "f") && include_tree::renders_link(out, "t");
}

bool skips_branch(const expansion_result &out)
{
    return include_tree::renders_link(out, "f") && !include_tree::renders_link(out, "t");
}

bool names_namespace(const expansion_result &out, std::string_view spelling)
{
    return out.error().code == meios::diagnostic_code::expression_error
        && out.error().message.find("'" + std::string(spelling) + "' names an include namespace") != std::string::npos;
}

}

TEST_CASE("a whole condition naming a nested namespace takes its truth", "[xacro][namespace]")
{
    const spaces held;
    REQUIRE(skips_branch(held.expand(guarded("if", "${o.i}"))));
    REQUIRE(takes_branch(held.expand(guarded("unless", "${o.i}"))));
    REQUIRE(takes_branch(held.expand(guarded("if", "${q.i}"))));
}

TEST_CASE("a conditional expression and not read a nested namespace by its truth", "[xacro][namespace]")
{
    const spaces held;
    REQUIRE(held.renders("${'a' if o.i else 'b'}", "b"));
    REQUIRE(held.renders("${'a' if q.i else 'b'}", "a"));
    REQUIRE(held.renders("l${not o.i}", "lTrue"));
    REQUIRE(held.renders("l${not q.i}", "lFalse"));
}

TEST_CASE("a nested namespace written as text still refuses with its dotted spelling", "[xacro][namespace]")
{
    const spaces held;
    REQUIRE(names_namespace(held.refused("l${o.i}"), "o.i"));
}

TEST_CASE("the left operand of and and or takes a namespace's truth", "[xacro][namespace]")
{
    const spaces held;
    REQUIRE(held.renders("l${n and 1}", "l1"));
    REQUIRE(held.renders("l${z or 2}", "l2"));
    REQUIRE(held.renders("l${q.i and 1}", "l1"));
    REQUIRE(held.renders("l${o.i or 3}", "l3"));
    REQUIRE(held.renders("l${math and 1}", "l1"));
    REQUIRE(held.renders("${'a' if n and 1 else 'b'}", "a"));
    REQUIRE(held.renders("${'a' if z or 0 else 'b'}", "b"));
}

TEST_CASE("a namespace that becomes the result of and or or still refuses", "[xacro][namespace]")
{
    const spaces held;
    for(const char *read : {"l${z and 1}", "l${n or 1}", "l${1 and n}", "l${0 or n}", "l${n}"})
    {
        DYNAMIC_SECTION(read)
        {
            REQUIRE(names_namespace(held.refused(read), read[3] == 'z' ? "z" : "n"));
        }
    }
}

TEST_CASE("equality compares a namespace as xacro compares it", "[xacro][namespace]")
{
    const spaces held;
    REQUIRE(held.renders("${'a' if n == 1 else 'b'}", "b"));
    REQUIRE(held.renders("${'a' if n != 1 else 'b'}", "a"));
    REQUIRE(held.renders("l${1 != n}", "lTrue"));
    REQUIRE(held.renders("l${n == n}", "lTrue"));
    REQUIRE(held.renders("l${n != n}", "lFalse"));
    REQUIRE(held.renders("l${n == z}", "lFalse"));
    REQUIRE(held.renders("l${o.i == o.i}", "lTrue"));
    REQUIRE(held.renders("l${z == o.i}", "lTrue"));
    REQUIRE(held.renders("l${not n == 1}", "lTrue"));
    REQUIRE(held.renders("l${n == 1 == 1}", "lFalse"));
}

TEST_CASE("ordering a namespace refuses as an expression error", "[xacro][namespace]")
{
    const spaces held;
    for(const char *read : {"l${n < 1}", "l${1 >= q.i}"})
    {
        DYNAMIC_SECTION(read)
        {
            const expansion_result out = held.refused(read);
            CHECK(out.error().code == meios::diagnostic_code::expression_error);
            CHECK(out.error().message.find("eval-python") == std::string::npos);
        }
    }
}

TEST_CASE("a namespace equal to another only by the names both bind is refused, not guessed", "[xacro][namespace]")
{
    const spaces held;
    for(const char *read : {"l${n == q.i}", "l${n != dict(w=7)}"})
    {
        DYNAMIC_SECTION(read)
        {
            const expansion_result out = held.refused(read);
            CHECK(out.error().code == meios::diagnostic_code::unsupported_expression);
            CHECK(out.error().message.find("eval-python") == std::string::npos);
        }
    }
}
