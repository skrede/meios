#include "sdf_tree.h"
#include "sdf_fixture.h"
#include "sdf_refused.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstdint>
#include <string_view>

using meios::diagnostic_code;

namespace
{

std::string pose_in(const std::string &frame)
{
    return "<pose relative_to=\"" + frame + "\">1 0 0 0 0 0</pose>";
}

std::string link_in(const std::string &name, const std::string &frame, const std::string &body = {})
{
    return "<link name=\"" + name + "\">" + pose_in(frame) + body + "</link>";
}

std::string tool(const std::string &name, const std::string &attached, const std::string &posed = {})
{
    return "<frame name=\"" + name + "\" attached_to=\"" + attached + "\">" + posed + "</frame>";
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
    CHECK(out.sink.floating_roots.empty());
    CHECK(out.errors == out.records.size());
    CHECK(coded(out, code) == out.records.size());
    std::vector<std::int32_t> lines;
    for(const meios::captured_diagnostic &one : out.records)
        lines.push_back(one.loc.line);
    return lines;
}

}

TEST_CASE("a pose in a frame the model does not have is refused at the name", "[sdf][frame_fault]")
{
    for(const std::string frame : {"tool", "world", "arm", "Base", "base::base", "shell"})
    {
        check_refused(in_model("<link name=\"base\"/>\n" + link_in("tip", frame)), diagnostic_code::unknown_frame, "'" + frame + "'");
        for(const std::string part : {"visual", "collision"})
            check_refused(in_link("\n<" + part + " name=\"shell\"><pose relative_to=\"" + frame + "\"/>" + whole_geometry + "</" + part + ">"), diagnostic_code::unknown_frame,
                          "<" + part + " name='shell'>");
    }
    const std::string text = in_model("<link name=\"base\">\n<pose degrees=\"true\" relative_to=\"tool\"/></link>");
    CHECK(spot(read_sdf(text).records.at(0).loc) == spot(text, "tool"));
}

TEST_CASE("the message for the world says that it is no frame of a model", "[sdf][frame_fault]")
{
    check_refused(in_model("\n" + link_in("base", " world ")), diagnostic_code::unknown_frame, "'world' is no frame of a model");
}

TEST_CASE("every unknown name is reported, in the order of the document", "[sdf][frame_fault]")
{
    CHECK(lines_of(on_lines({link_in("a", "none"), link_in("b", "a"), link_in("c", "nothing")}), diagnostic_code::unknown_frame) == std::vector<std::int32_t>{2, 4});
    const std::string hull   = "\n<collision name=\"hull\"><pose relative_to=\"none\"/>" + whole_geometry + "</collision>";
    const std::string mixed  = "<link name=\"a\">" + hull + '\n' + shell("none") + "\n<pose relative_to=\"none\"/></link>\n" + link_in("b", "none");
    const std::string marked = in_sdf("<model name=\"arm\"\n canonical_link=\"none\">" + mixed + "</model>");
    CHECK(lines_of(marked, diagnostic_code::unknown_frame) == std::vector<std::int32_t>{2, 3, 4, 5, 6});
}

TEST_CASE("a ring of poses is refused once, at its last member in the document", "[sdf][frame_fault]")
{
    check_refused(in_model("\n" + link_in("base", "base")), diagnostic_code::frame_cycle, "'base'");
    check_refused(in_model(link_in("a", "b") + "\n" + link_in("b", "a")), diagnostic_code::frame_cycle, "'b' is measured in itself, by way of 'a'");
    check_refused(in_model(link_in("a", "b") + link_in("b", "c") + "\n" + link_in("c", "a")), diagnostic_code::frame_cycle, "'c' is measured in itself, by way of 'a', 'b'");
    check_refused(in_model(link_in("c", "a") + link_in("b", "c") + "\n" + link_in("a", "b")), diagnostic_code::frame_cycle, "'a' is measured in itself, by way of 'b', 'c'");
    const std::string text = in_model(link_in("a", "b") + "<link name=\"b\"><pose degrees=\"true\" relative_to=\" a\"/></link>");
    CHECK(spot(read_sdf(text).records.at(0).loc) == spot(text, " a\"/>"));
}

TEST_CASE("a frame attached to one that is not there is refused at the name", "[sdf][frame_fault]")
{
    for(const std::string frame : {"none", "world", "arm", "Base"})
        check_refused(in_model("<link name=\"base\"/>\n" + tool("tool", frame)), diagnostic_code::unknown_frame, "'attached_to' on <frame name='tool'>");
    const std::string text = on_lines({link_in("a", "none"), tool("tool", " none", "\n" + pose_in("nothing")), tool("tip", "a", pose_in("none")), link_in("b", "world")});
    CHECK(lines_of(text, diagnostic_code::unknown_frame) == std::vector<std::int32_t>{2, 3, 4, 5, 6});
    CHECK(spot(read_sdf(text).records.at(1).loc) == spot(text, " none\">\n"));
}

TEST_CASE("frames attached to each other are refused once, at the last one in the document", "[sdf][frame_fault]")
{
    const std::string base = "<link name=\"base\"/>";
    check_refused(in_model(base + "\n" + tool("a", "a")), diagnostic_code::frame_cycle, "'attached_to' on <frame name='a'> is refused: 'a' is attached to itself");
    check_refused(in_model(base + tool("a", "b") + "\n" + tool("b", "a")), diagnostic_code::frame_cycle, "'b' is attached to itself, by way of 'a'");
    check_refused(in_model(base + tool("a", "b", pose_in("base")) + "\n" + tool("b", "a", pose_in("a"))), diagnostic_code::frame_cycle, "'b' is attached to itself, by way of 'a'");
}

TEST_CASE("a frame and what is measured in it cannot place each other", "[sdf][frame_fault]")
{
    const std::string base = "<link name=\"base\"/>";
    const std::string held = tool("a", "b");
    const std::string free = tool("b", "", pose_in("a"));
    check_refused(in_model(base + held + "\n" + free), diagnostic_code::frame_cycle, "'relative_to' on <pose> is refused: 'b' is measured in itself, by way of 'a'");
    check_refused(in_model(base + free + "\n" + held), diagnostic_code::frame_cycle, "'attached_to' on <frame name='a'> is refused: 'a' is measured in itself, by way of 'b'");
    const std::string posed = tool("a", "base", pose_in("tip"));
    check_refused(in_model(base + posed + "\n" + link_in("tip", "a")), diagnostic_code::frame_cycle, "'tip' is measured in itself, by way of 'a'");
    check_refused(in_model(base + link_in("tip", "a") + "\n" + posed), diagnostic_code::frame_cycle, "'relative_to' on <pose> is refused: 'a' is measured in itself, by way of 'tip'");
}

TEST_CASE("each ring gives one record, and what hangs on it none", "[sdf][frame_fault]")
{
    CHECK(lines_of(on_lines({link_in("a", "b"), link_in("c", "d"), link_in("d", "c"), link_in("b", "a")}), diagnostic_code::frame_cycle) == std::vector<std::int32_t>{4, 5});
    CHECK(lines_of(on_lines({link_in("x", "a"), link_in("a", "b"), link_in("b", "a"), link_in("y", "x", shell("a"))}), diagnostic_code::frame_cycle) == std::vector<std::int32_t>{4});
}

TEST_CASE("an unknown name ends the read before the rings are looked for", "[sdf][frame_fault]")
{
    CHECK(lines_of(on_lines({link_in("a", "a"), link_in("b", "none")}), diagnostic_code::unknown_frame) == std::vector<std::int32_t>{3});
}

TEST_CASE("names are compared by their bytes, and white space counts in a name but not around a reference", "[sdf][frame_fault]")
{
    const std::string composed = "\xC3\xA9";
    const std::string combined = "e\xCC\x81";
    CHECK(read_sdf(in_model(link_in("tip", composed) + "<link name=\"" + composed + "\"/>")).sink.links.size() == 2);
    CHECK(read_sdf(in_model(link_in("tip", "&#233;") + "<link name=\"" + composed + "\"/>")).sink.links.size() == 2);
    CHECK(read_sdf(in_model(link_in("tip", "\n tool\t") + "<link name=\"tool\"/>")).sink.links.size() == 2);
    check_refused(in_model("<link name=\"" + combined + "\"/>\n" + link_in("tip", composed)), diagnostic_code::unknown_frame, composed);
    check_refused(in_model("<link name=\"tool\"/>\n" + link_in("tip", "Tool")), diagnostic_code::unknown_frame, "'Tool'");
    for(const char *frame : {" tool ", "tool"})
        check_refused(in_model("<link name=\" tool \"/>\n" + link_in("tip", frame)), diagnostic_code::unknown_frame, "'tool'");
}

TEST_CASE("a place too far away for a number is refused at the pose that leads there", "[sdf][frame_fault]")
{
    const std::string far = "<link name=\"far\"><pose>1.5e308 0 0 0 0 0</pose></link>";
    const auto posed      = [](const std::string &frame, const std::string &x) { return "<pose relative_to=\"" + frame + "\">" + x + " 0 0 0 0 0</pose>"; };
    check_refused(in_model("<link name=\"base\"/>" + far + "\n<link name=\"out\">" + posed("far", "1e308") + "</link>" + link_in("beyond", "out")), diagnostic_code::malformed_pose,
                  "'out'");
    for(const std::string part : {"visual", "collision"})
        check_refused(in_model("<link name=\"base\"/>" + far + "<link name=\"tip\"><pose>-1e308 0 0 0 0 0</pose>\n<" + part + " name=\"shell\">" + posed("far", "0") + whole_geometry +
                               "</" + part + "></link>"),
                      diagnostic_code::malformed_pose, "<" + part + " name='shell'>");
}
