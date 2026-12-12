#include "xacro_include_tree.h"

#include <meios/xacro.h>

#include <meios/io/source_stack.h>

#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/diagnostic_code.h>
#include <meios/diagnostic/capturing_log_sink.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstdint>
#include <algorithm>
#include <filesystem>
#include <string_view>

namespace
{

constexpr std::string_view forbidden[] = {"&#x1F;", "&#0;", "&#xD800;", "&#xFFFE;", "&#x110000;", "&#4294967361;"};

const std::string prolog = "<?xml version=\"1.0\"?>\n<robot name=\"probe\" xmlns:xacro=\"http://www.ros.org/wiki/xacro\">\n";

std::filesystem::path probe_document()
{
    return "probe.xacro";
}

std::string in_attribute(std::string_view reference)
{
    return prolog + "  <link name=\"l" + std::string(reference) + "x\"/>\n</robot>\n";
}

std::string in_text(std::string_view reference)
{
    return prolog + "  <link name=\"l\"><t>a\n    t" + std::string(reference) + "u</t></link>\n</robot>\n";
}

std::string in_link(std::string_view body)
{
    return prolog + "  <link name=\"l\">" + std::string(body) + "</link>\n</robot>\n";
}

include_tree::expansion_result expand(const std::string &text)
{
    meios::log_sink silent;
    meios::source_stack sources;
    return include_tree::expand_text(text, probe_document(), sources, silent);
}

bool holds_control_byte(std::string_view text)
{
    return std::any_of(text.begin(), text.end(), [](char c) { return static_cast<unsigned char>(c) < 0x20; });
}

void refuses_at(const include_tree::expansion_result &out, std::string_view reference, const std::filesystem::path &file, std::int32_t line)
{
    INFO(reference);
    REQUIRE_FALSE(out.has_value());
    CHECK(out.error().code == meios::diagnostic_code::xacro_parse_error);
    CHECK(out.error().loc.file == file);
    CHECK(out.error().loc.line == line);
    CHECK(out.error().message.find(reference) != std::string::npos);
    CHECK_FALSE(holds_control_byte(out.error().message));
}

}

TEST_CASE("a character reference XML 1.0 forbids refuses the document at its line", "[xacro][forbidden_reference]")
{
    for(std::string_view reference : forbidden)
    {
        refuses_at(expand(in_attribute(reference)), reference, probe_document(), 3);
        refuses_at(expand(in_text(reference)), reference, probe_document(), 4);
    }
}

TEST_CASE("a tab reference and a reference inside a comment or CDATA still load", "[xacro][forbidden_reference]")
{
    CHECK(expand(in_attribute("&#9;")).has_value());
    CHECK(expand(in_link("<!-- &#1; -->")).has_value());
    CHECK(expand(in_link("<t><![CDATA[&#1;]]></t>")).has_value());
}

TEST_CASE("a reference pugixml leaves as text is not judged", "[xacro][forbidden_reference]")
{
    CHECK(expand(in_attribute("&#X41;")).has_value());
    CHECK(expand(in_attribute("&#;")).has_value());
}

TEST_CASE("a forbidden reference in an included document refuses at the included document's line", "[xacro][forbidden_reference]")
{
    const include_tree::tree held;
    held.write("inc.xacro", in_attribute("&#x1F;"));
    const std::filesystem::path top = held.write("top.xacro", include_tree::robot(include_tree::include("inc.xacro")));
    meios::log_sink silent;
    meios::source_stack sources;
    const include_tree::expansion_result out = include_tree::expand_file(top, sources, silent);
    REQUIRE_FALSE(out.has_value());
    CHECK(out.error().code == meios::diagnostic_code::xacro_parse_error);
    CHECK(out.error().loc.file.filename() == "inc.xacro");
    CHECK(out.error().loc.line == 3);
    CHECK(out.error().message.find("&#x1F;") != std::string::npos);
}

TEST_CASE("the argument scan reports a forbidden reference at its line and finds no argument", "[xacro][forbidden_reference]")
{
    const auto declares = [](std::string_view reference) { return prolog + "  <xacro:arg name=\"a\" default=\"" + std::string(reference) + "\"/>\n</robot>\n"; };
    meios::log_sink silent;
    meios::capturing_log_sink capture{silent};
    CHECK(meios::scan_args(std::string_view(declares("&#0;")), capture).empty());
    REQUIRE(capture.errors() == 1);
    CHECK(capture.first()->code == meios::diagnostic_code::xacro_parse_error);
    CHECK(capture.first()->loc.line == 3);
    CHECK(capture.first()->message.find("&#0;") != std::string::npos);
    const std::vector<meios::arg_declaration> found = meios::scan_args(std::string_view(declares("&#9;")), capture);
    REQUIRE(found.size() == 1);
    CHECK(found.front().name == "a");
}
