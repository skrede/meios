#include "xacro_include_tree.h"

#include <meios/xacro.h>

#include <meios/io/source_stack.h>

#include <meios/diagnostic/level.h>
#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/diagnostic_code.h>
#include <meios/diagnostic/source_location.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <algorithm>
#include <filesystem>

namespace
{

struct record
{
    meios::level lvl;
    meios::diagnostic_code code;
    meios::source_location loc;
    std::string message;
};

class recording_sink final : public meios::log_sink
{
public:
    recording_sink()
            : m_records()
    {
    }

    using meios::log_sink::log;

    void log(meios::level lvl, const std::string &message) override
    {
        log(lvl, meios::source_location{}, message);
    }

    void log(meios::level lvl, const meios::source_location &loc, const std::string &message) override
    {
        log(lvl, meios::diagnostic_code::unspecified, loc, message);
    }

    void log(meios::level lvl, meios::diagnostic_code code, const meios::source_location &loc, const std::string &message) override
    {
        m_records.push_back(record{ lvl, code, loc, message });
    }

    const std::vector<record> &records() const
    {
        return m_records;
    }

private:
    std::vector<record> m_records;
};

std::size_t at_level(const recording_sink &sink, meios::level lvl)
{
    return static_cast<std::size_t>(std::ranges::count(sink.records(), lvl, &record::lvl));
}

std::size_t mentioning(const recording_sink &sink, const std::string &text)
{
    return static_cast<std::size_t>(std::ranges::count_if(sink.records(), [&text](const record &each) { return each.message.find(text) != std::string::npos; }));
}

include_tree::expansion_result expand_top(const include_tree::tree &held, const std::string &include_element, recording_sink &sink)
{
    const std::string text = "<robot name=\"probe\" xmlns:xacro=\"http://www.ros.org/wiki/xacro\">\n" + include_element + "\n<link name=\"l\"/>\n</robot>\n";
    meios::source_stack sources;
    return include_tree::expand_file(held.write("doc/top.xacro", text), sources, sink);
}

// An included file that is read leaves its own optional include's note behind, so the absence of the note shows the file was never read.
std::string leaves_note(const std::string &link)
{
    return include_tree::robot("<xacro:include filename=\"absent_" + link + ".xacro\" optional=\"true\"/><link name=\"" + link + "\"/>");
}

void refuses_whole(const include_tree::expansion_result &out, const recording_sink &sink)
{
    REQUIRE_FALSE(out.has_value());
    INFO(out.error().message);
    CHECK(out.error().code == meios::diagnostic_code::uncontained_asset);
    CHECK(out.error().loc.line == 2);
    CHECK(mentioning(sink, "absent_a.xacro") == 0);
}

}

TEST_CASE("a pattern matching nothing warns at the include and includes nothing", "[xacro][include][glob]")
{
    const include_tree::tree held;
    recording_sink sink;
    const include_tree::expansion_result out = expand_top(held, include_tree::include("nomatch_*.xacro"), sink);
    REQUIRE(include_tree::renders_link(out, "l"));
    REQUIRE(at_level(sink, meios::level::warn) == 1);
    const std::vector<record>::const_iterator warning = std::ranges::find(sink.records(), meios::level::warn, &record::lvl);
    CHECK(warning->code == meios::diagnostic_code::unmatched_include_glob);
    CHECK(warning->loc.line == 2);
    CHECK(warning->message.find("nomatch_*.xacro") != std::string::npos);
}

TEST_CASE("an optional pattern matching nothing includes nothing and warns not", "[xacro][include][glob]")
{
    const include_tree::tree held;
    recording_sink sink;
    const include_tree::expansion_result out = expand_top(held, "<xacro:include filename=\"nomatch_*.xacro\" optional=\"true\"/>", sink);
    REQUIRE(include_tree::renders_link(out, "l"));
    CHECK(at_level(sink, meios::level::warn) == 0);
    CHECK(std::ranges::count(sink.records(), meios::diagnostic_code::unmatched_include_glob, &record::code) == 0);
}

TEST_CASE("a match outside the admitted roots refuses the whole include", "[xacro][include][glob]")
{
    const include_tree::tree held;
    held.write("out/a.xacro", leaves_note("a"));
    recording_sink sink;
    refuses_whole(expand_top(held, include_tree::include("../out/*.xacro"), sink), sink);
}

TEST_CASE("a link among the matches leading outside the roots refuses before any match is included", "[xacro][include][glob]")
{
    const include_tree::tree held;
    held.write("doc/inc/a.xacro", leaves_note("a"));
    held.write("out/b.xacro", leaves_note("b"));
    if(!include_tree::linked(held.root() / "out" / "b.xacro", held.root() / "doc" / "inc" / "b.xacro"))
        SKIP("this host cannot create a symlink");
    recording_sink sink;
    refuses_whole(expand_top(held, include_tree::include("inc/*.xacro"), sink), sink);
}
