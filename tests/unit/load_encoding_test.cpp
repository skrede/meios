#include "wide_text.h"
#include "xacro_include_tree.h"

#include <meios/io.h>
#include <meios/sdf.h>
#include <meios/urdf.h>
#include <meios/xacro.h>
#include <meios/sink/world_recorder.h>
#include <meios/diagnostic/capturing_log_sink.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <algorithm>
#include <functional>
#include <filesystem>
#include <string_view>

namespace
{

using encoder = std::function<std::string(const std::u32string &)>;

const std::u32string umlauts(40, U'\u00E6');
const std::u32string comment = U"<!-- " + umlauts + U"\n" + umlauts + U" -->\n";

std::vector<encoder> encoders()
{
    std::vector<encoder> out;
    for(const wide_text::encoding &as : {wide_text::utf16le, wide_text::utf16be, wide_text::utf32le, wide_text::utf32be, wide_text::utf16le_unmarked, wide_text::utf32be_unmarked})
        out.push_back([as](const std::u32string &text) { return wide_text::encoded(text, as); });
    return out;
}

std::string utf8(const std::u32string &text)
{
    std::string out;
    for(const char32_t one : text)
        meios::detail::append_utf8(out, one);
    return out;
}

std::string latin1(const std::u32string &text)
{
    std::string out;
    for(const char32_t one : text)
        out += static_cast<char>(one);
    return out;
}

using lines = std::vector<std::string>;

lines told(const meios::capturing_log_sink &log)
{
    lines out;
    for(const meios::captured_diagnostic &one : log.records())
        out.push_back(meios::to_string(one.loc) + ' ' + one.message);
    return out;
}

template <typename Load>
lines loaded(const std::filesystem::path &path, const Load &load)
{
    meios::log_sink silent;
    meios::capturing_log_sink log(silent);
    meios::source_stack sources;
    const auto result = load(path, sources, log);
    lines out         = told(log);
    if(!result)
        out.push_back(meios::to_string(result.error().loc) + ' ' + result.error().message);
    else
        for(const meios::extension &one : result->robot.extensions)
            out.push_back(meios::to_string(one.loc) + ' ' + one.local);
    return out;
}

lines loaded_urdf(const std::filesystem::path &path)
{
    return loaded(path, [](const auto &at, auto &sources, auto &log) { return meios::load_urdf(at, meios::urdf_load_options{}, sources, log); });
}

lines loaded_sdf(const std::filesystem::path &path)
{
    return loaded(path, [](const auto &at, auto &sources, auto &log) { return meios::load_sdf(at, meios::sdf_load_options{}, sources, log); });
}

std::string expanded(const std::string &text)
{
    meios::log_sink silent;
    meios::source_stack sources;
    const auto result = include_tree::expand_text(text, "r.xacro", sources, silent);
    REQUIRE_FALSE(result.has_value());
    return meios::to_string(result.error().loc) + ' ' + result.error().message;
}

lines scanned(const std::string &text)
{
    meios::log_sink silent;
    meios::capturing_log_sink log(silent);
    meios::scan_args(std::string_view(text), log);
    return told(log);
}

lines parsed(const std::string &text)
{
    meios::log_sink silent;
    meios::capturing_log_sink log(silent);
    meios::source_stack sources;
    meios::core_evaluator eval;
    meios::parse_context context{sources, eval, log, meios::missing_asset::warn, meios::topology_policy::fail, meios::material_policy::warn, meios::strictness::fail, "r.urdf", {}, {}, {}, {}};
    meios::world_recorder recorder(log, meios::topology_policy::fail);
    meios::basic_parser<meios::urdf_reader>(context).parse(text, recorder);
    return told(log);
}

bool tells(const lines &all, std::string_view part)
{
    return std::ranges::any_of(all, [part](const std::string &one) { return one.find(part) != std::string::npos; });
}

const std::u32string declared = U"<?xml version=\"1.0\" encoding=\"ISO-8859-1\"?>";
const std::u32string urdf = U"<robot name=\"r\">\n" + comment + U"<link name=\"a\"/>\n  <bogus/>\n</robot>\n";
const std::u32string sdf  = U"<sdf version=\"1.12\">\n" + comment + U"<model name=\"m\" xmlns:e=\"urn:e\">\n<link name=\"a\">\n   <e:note/></link>\n<joint name=\"j\" type=\"hinge\"/>\n</model>\n</sdf>\n";

}

TEST_CASE("a load says the same of a URDF document in every encoding", "[load][encoding]")
{
    const include_tree::tree held;
    const lines expected = loaded_urdf(held.write("r.urdf", utf8(urdf)));
    REQUIRE(tells(expected, "r.urdf:5:4 "));
    for(const encoder &encoded : encoders())
        CHECK(loaded_urdf(held.write("r.urdf", encoded(urdf))) == expected);
    CHECK(tells(loaded_urdf(held.write("r.urdf", latin1(declared + urdf))), "r.urdf:5:4 "));
    CHECK(loaded_urdf(held.write("r.urdf", "\xEF\xBB\xBF" + utf8(urdf))) == expected);
}

TEST_CASE("a load says the same of an SDF document in every encoding", "[load][encoding]")
{
    const include_tree::tree held;
    const std::u32string sound = std::u32string(sdf).replace(sdf.find(U"<joint"), std::u32string_view(U"<joint name=\"j\" type=\"hinge\"/>").size(), U"");
    for(const std::u32string &text : {sdf, sound})
    {
        const lines expected = loaded_sdf(held.write("m.sdf", utf8(text)));
        REQUIRE(tells(expected, text == sdf ? "m.sdf:7:2 " : "m.sdf:6:5 note"));
        for(const encoder &encoded : encoders())
            CHECK(loaded_sdf(held.write("m.sdf", encoded(text))) == expected);
        CHECK(loaded_sdf(held.write("m.sdf", latin1(declared + text))) == expected);
    }
}

TEST_CASE("an expansion says the same of a document and its include in every encoding", "[load][encoding]")
{
    const include_tree::tree held;
    const std::u32string head = U"<robot name=\"r\" xmlns:xacro=\"http://www.ros.org/wiki/xacro\">\n" + comment;
    const std::u32string main = head + U"<xacro:include filename=\"part.xacro\"/>\n</robot>\n";
    const std::u32string part = head + U"<link name=\"\u00E6 ${absent}\"/>\n</robot>\n";
    held.write("part.xacro", utf8(part));
    const lines expected = loaded_urdf(held.write("r.xacro", utf8(main)));
    REQUIRE(tells(expected, "part.xacro:4:"));
    for(const encoder &encoded : encoders())
    {
        held.write("part.xacro", encoded(part));
        CHECK(loaded_urdf(held.write("r.xacro", encoded(main))) == expected);
    }
    held.write("part.xacro", latin1(declared + part));
    CHECK(loaded_urdf(held.write("r.xacro", latin1(declared + main))) == expected);
}

TEST_CASE("a text that is expanded, scanned or parsed without a load is located in every encoding", "[load][encoding]")
{
    for(const encoder &encoded : encoders())
    {
        CHECK(expanded(encoded(U"<robot name=\"r\">\n" + comment + U"<link name=\"${absent}\"/>\n</robot>\n")).starts_with("r.xacro:4:"));
        CHECK(tells(scanned(encoded(comment + U"<robot></bogus>")), ":3:"));
        CHECK(tells(parsed(encoded(urdf)), "r.urdf:5:4 "));
    }
}

TEST_CASE("a byte-order mark takes no column of the first line", "[load][encoding]")
{
    const include_tree::tree held;
    const std::u32string line = U"<robot name=\"r\"><link name=\"a\"/><bogus/></robot>";
    const lines expected      = loaded_urdf(held.write("r.urdf", utf8(line)));
    REQUIRE(tells(expected, "r.urdf:1:34 "));
    CHECK(loaded_urdf(held.write("r.urdf", "\xEF\xBB\xBF" + utf8(line))) == expected);
    for(const encoder &encoded : encoders())
        CHECK(loaded_urdf(held.write("r.urdf", encoded(line))) == expected);
}

TEST_CASE("a zip archive in place of a document is named as one", "[load][encoding]")
{
    const include_tree::tree held;
    const std::string archive = "PK\3\4 and more\n";
    CHECK(tells(loaded_urdf(held.write("r.urdf", archive)), "the document is a zip archive"));
    CHECK(tells(loaded_sdf(held.write("m.sdf", archive)), "the document is a zip archive"));
    CHECK(tells(loaded_urdf(held.write("r.xacro", include_tree::robot(include_tree::include("r.urdf")))), "the document is a zip archive"));
    CHECK(expanded(archive).find("the document is a zip archive") != std::string::npos);
}
