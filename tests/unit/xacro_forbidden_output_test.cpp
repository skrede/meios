#include "xacro_include_tree.h"

#include <meios/xacro.h>

#include <meios/io/source_stack.h>

#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/diagnostic_code.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <algorithm>
#include <string_view>

namespace
{

const std::string prolog = "<?xml version=\"1.0\"?>\n<robot name=\"probe\" xmlns:xacro=\"http://www.ros.org/wiki/xacro\">\n";

include_tree::expansion_result expand(std::string_view body)
{
    meios::log_sink silent;
    meios::source_stack sources;
    return include_tree::expand_text(prolog + "  " + std::string(body) + "\n</robot>\n", "probe.xacro", sources, silent);
}

bool holds_control_byte(std::string_view text)
{
    return std::any_of(text.begin(), text.end(), [](char c) { return static_cast<unsigned char>(c) < 0x20; });
}

void refuses_naming(std::string_view body, std::string_view point)
{
    INFO(body);
    const include_tree::expansion_result out = expand(body);
    REQUIRE_FALSE(out.has_value());
    CHECK(out.error().code == meios::diagnostic_code::xacro_structural_error);
    CHECK(out.error().loc.line == 3);
    CHECK(out.error().message.find(point) != std::string::npos);
    CHECK_FALSE(holds_control_byte(out.error().message));
}

void renders(std::string_view body, std::string_view span)
{
    INFO(body);
    const include_tree::expansion_result out = expand(body);
    REQUIRE(out.has_value());
    INFO(out->document);
    CHECK(out->document.find(span) != std::string::npos);
}

}

TEST_CASE("a forbidden character an evaluation writes into an attribute refuses at its element", "[xacro][forbidden_output]")
{
    refuses_naming(R"(<link name="l${'%c' % 1}x"/>)", "U+0001");
    refuses_naming(R"(<link name="${'%c' % 0}"/>)", "U+0000");
}

TEST_CASE("an allowed character or a comparison over a forbidden one still renders", "[xacro][forbidden_output]")
{
    renders(R"(<link name="l${'%c' % 9}x"/>)", "<link name=\"l&#09;x\"");
    renders(R"(<link name="l${'%c' % 1 == 'x'}"/>)", "<link name=\"lFalse\"");
}

TEST_CASE("a forbidden character an evaluation writes into text or a constructed attribute refuses at its element", "[xacro][forbidden_output]")
{
    refuses_naming(R"(<link name="l"><l>${'%c' % 2}</l></link>)", "U+0002");
    refuses_naming(R"(<link name="l"><l a="l${'%c' % 65534}x"/></link>)", "U+FFFE");
    refuses_naming(R"(<link name="l"><xacro:attribute name="a" value="${'%c' % 0}"/></link>)", "U+0000");
    refuses_naming("<link name=\"l\"><t><![CDATA[a" + std::string(1, '\x05') + "b]]></t></link>", "U+0005");
}

TEST_CASE("a comparison over a produced NUL renders and a surrogate still refuses where it is produced", "[xacro][forbidden_output]")
{
    renders("<xacro:property name=\"p\" value=\"${'%c' % 0}\"/>\n  <link name=\"l${p != ''}\"/>", "<link name=\"lTrue\"");
    const include_tree::expansion_result out = expand(R"(<link name="l${'%c' % 55296}x"/>)");
    REQUIRE_FALSE(out.has_value());
    CHECK(out.error().message.find("surrogate") != std::string::npos);
}

TEST_CASE("U+0003 or U+0004 an evaluation writes refuses like any other forbidden character", "[xacro][forbidden_output]")
{
    refuses_naming(R"(<link name="l${'%c' % 3}x"/>)", "U+0003");
    refuses_naming(R"(<xacro:property name="p" value="${'%c' % 3}"/><link name="l${p}x"/>)", "U+0003");
    refuses_naming(R"(<link name="${'%c' % 3}"/>)", "U+0003");
    refuses_naming(R"(<link name="l${'%c' % 4 + 'inf'}x"/>)", "U+0004");
}

TEST_CASE("a null or non-finite result still renders its spelling", "[xacro][forbidden_output]")
{
    renders(R"(<link name="l${None}x"/>)", "<link name=\"lNonex\"");
    renders(R"(<xacro:property name="p" value="${None}"/><link name="l${p}x" a="${p}"/>)", "a=\"None\"");
    renders(R"(<xacro:property name="q" value="1e400"/><link name="l${q}x" a="${-q}"/>)", "<link name=\"linfx\" a=\"-inf\"");
}
