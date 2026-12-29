#include "sdf_tree.h"
#include "sdf_fixture.h"
#include "sdf_refused.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <string_view>

using meios::diagnostic_code;

namespace
{

constexpr std::size_t chain_length = 100000;

std::string link(const std::string &name, const std::string &frame, const std::string &body = {})
{
    return "<link name=\"" + name + "\"><pose relative_to=\"" + frame + "\">1 0 0 0 0 0</pose>" + body + "</link>";
}

std::string shell(const std::string &frame)
{
    return "<visual name=\"shell\"><pose relative_to=\"" + frame + "\"/>" + whole_geometry + "</visual>";
}

std::string on_lines(const std::vector<std::string> &links)
{
    std::string body;
    for(const std::string &one : links)
        body += '\n' + one;
    return in_model(body);
}

// The line of each record, after checking that all have the code and that nothing arrived.
std::vector<std::int32_t> lines_of(const std::string &text, diagnostic_code code)
{
    CAPTURE(text);
    const sdf_reading out = read_sdf(text);
    CHECK(out.sink.calls.empty());
    CHECK(out.free_roots.empty());
    CHECK(out.errors == out.records.size());
    CHECK(coded(out, code) == out.records.size());
    std::vector<std::int32_t> lines;
    for(const meios::captured_diagnostic &one : out.records)
        lines.push_back(one.loc.line);
    return lines;
}

// Each link is measured in the next, and the last one in the given frame.
std::string chained(const std::string &last)
{
    std::string body;
    for(std::size_t at = 0; at < chain_length; ++at)
        body += link("l" + std::to_string(at), at + 1 == chain_length ? last : "l" + std::to_string(at + 1));
    return in_model(body);
}

}

TEST_CASE("a pose in a frame the model does not have is refused at the name", "[sdf][frame_fault]")
{
    for(const std::string frame : {"tool", "world", "arm", "Base", "base::base", "shell"})
    {
        check_refused(in_model("<link name=\"base\"/>\n" + link("tip", frame)), diagnostic_code::unknown_frame, "'" + frame + "'");
        for(const std::string part : {"visual", "collision"})
            check_refused(in_link("\n<" + part + " name=\"shell\"><pose relative_to=\"" + frame + "\"/>" + whole_geometry + "</" + part + ">"), diagnostic_code::unknown_frame,
                          "<" + part + " name='shell'>");
    }
    const std::string text = in_model("<link name=\"base\">\n<pose degrees=\"true\" relative_to=\"tool\"/></link>");
    CHECK(spot(read_sdf(text).records.at(0).loc) == spot(text, "tool"));
}

TEST_CASE("the message for the world says that it is no frame of a model", "[sdf][frame_fault]")
{
    check_refused(in_model("\n" + link("base", " world ")), diagnostic_code::unknown_frame, "'world' is no frame of a model");
}

TEST_CASE("every unknown name is reported, in the order of the document", "[sdf][frame_fault]")
{
    CHECK(lines_of(on_lines({link("a", "none"), link("b", "a"), link("c", "nothing")}), diagnostic_code::unknown_frame) == std::vector<std::int32_t>{2, 4});
    const std::string hull   = "\n<collision name=\"hull\"><pose relative_to=\"none\"/>" + whole_geometry + "</collision>";
    const std::string mixed  = "<link name=\"a\">" + hull + '\n' + shell("none") + "\n<pose relative_to=\"none\"/></link>\n" + link("b", "none");
    const std::string marked = in_sdf("<model name=\"arm\"\n canonical_link=\"none\">" + mixed + "</model>");
    CHECK(lines_of(marked, diagnostic_code::unknown_frame) == std::vector<std::int32_t>{2, 3, 4, 5, 6});
}

TEST_CASE("a ring of poses is refused once, at its last member in the document", "[sdf][frame_fault]")
{
    check_refused(in_model("\n" + link("base", "base")), diagnostic_code::frame_cycle, "'base'");
    check_refused(in_model(link("a", "b") + "\n" + link("b", "a")), diagnostic_code::frame_cycle, "'b' is measured in itself, by way of 'a'");
    check_refused(in_model(link("a", "b") + link("b", "c") + "\n" + link("c", "a")), diagnostic_code::frame_cycle, "'c' is measured in itself, by way of 'a', 'b'");
    check_refused(in_model(link("c", "a") + link("b", "c") + "\n" + link("a", "b")), diagnostic_code::frame_cycle, "'a' is measured in itself, by way of 'b', 'c'");
    const std::string text = in_model(link("a", "b") + "<link name=\"b\"><pose degrees=\"true\" relative_to=\" a\"/></link>");
    CHECK(spot(read_sdf(text).records.at(0).loc) == spot(text, " a\"/>"));
}

TEST_CASE("each ring gives one record, and what hangs on it none", "[sdf][frame_fault]")
{
    CHECK(lines_of(on_lines({link("a", "b"), link("c", "d"), link("d", "c"), link("b", "a")}), diagnostic_code::frame_cycle) == std::vector<std::int32_t>{4, 5});
    CHECK(lines_of(on_lines({link("x", "a"), link("a", "b"), link("b", "a"), link("y", "x", shell("a"))}), diagnostic_code::frame_cycle) == std::vector<std::int32_t>{4});
}

TEST_CASE("an unknown name ends the read before the rings are looked for", "[sdf][frame_fault]")
{
    CHECK(lines_of(on_lines({link("a", "a"), link("b", "none")}), diagnostic_code::unknown_frame) == std::vector<std::int32_t>{3});
}

TEST_CASE("names are compared by their bytes, and white space counts in a name but not around a reference", "[sdf][frame_fault]")
{
    const std::string composed = "\xC3\xA9";
    const std::string combined = "e\xCC\x81";
    CHECK(read_sdf(in_model(link("tip", composed) + "<link name=\"" + composed + "\"/>")).sink.links.size() == 2);
    CHECK(read_sdf(in_model(link("tip", "&#233;") + "<link name=\"" + composed + "\"/>")).sink.links.size() == 2);
    CHECK(read_sdf(in_model(link("tip", "\n tool\t") + "<link name=\"tool\"/>")).sink.links.size() == 2);
    check_refused(in_model("<link name=\"" + combined + "\"/>\n" + link("tip", composed)), diagnostic_code::unknown_frame, composed);
    check_refused(in_model("<link name=\"tool\"/>\n" + link("tip", "Tool")), diagnostic_code::unknown_frame, "'Tool'");
    for(const char *frame : {" tool ", "tool"})
        check_refused(in_model("<link name=\" tool \"/>\n" + link("tip", frame)), diagnostic_code::unknown_frame, "'tool'");
}

TEST_CASE("a place too far away for a number is refused at the pose that leads there", "[sdf][frame_fault]")
{
    const std::string far = "<link name=\"far\"><pose>1.5e308 0 0 0 0 0</pose></link>";
    const auto posed      = [](const std::string &frame, const std::string &x) { return "<pose relative_to=\"" + frame + "\">" + x + " 0 0 0 0 0</pose>"; };
    check_refused(in_model("<link name=\"base\"/>" + far + "\n<link name=\"out\">" + posed("far", "1e308") + "</link>" + link("beyond", "out")), diagnostic_code::malformed_pose,
                  "'out'");
    for(const std::string part : {"visual", "collision"})
        check_refused(in_model("<link name=\"base\"/>" + far + "<link name=\"tip\"><pose>-1e308 0 0 0 0 0</pose>\n<" + part + " name=\"shell\">" + posed("far", "0") + whole_geometry +
                               "</" + part + "></link>"),
                      diagnostic_code::malformed_pose, "<" + part + " name='shell'>");
}

TEST_CASE("a chain of many links is followed to its end", "[sdf][frame_fault]")
{
    const sdf_reading out = read_sdf(chained("__model__"));
    CHECK(out.records.empty());
    REQUIRE(out.sink.links.size() == chain_length);
    CHECK(out.sink.frames.at(0).body == "l0");
    CHECK(out.sink.frames.at(0).offset.translation.x == -100000.0);
}

TEST_CASE("a ring of many links gives one short record", "[sdf][frame_fault]")
{
    const sdf_reading out = read_sdf(chained("l0"));
    CHECK(out.sink.calls.empty());
    REQUIRE(out.records.size() == 1);
    CHECK(coded(out, diagnostic_code::frame_cycle, "'l99999' is measured in itself, by way of 'l0', 'l1', 'l2', 'l3', 'l4', 'l5', 'l6' and 99992 more") == 1);
    CHECK(out.records.front().message.size() < 300);
}
