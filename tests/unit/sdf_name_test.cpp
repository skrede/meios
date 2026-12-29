#include "sdf_fixture.h"
#include "sdf_refused.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstdint>

using meios::diagnostic_code;

namespace
{

std::string shape(const std::string &kind, const std::string &attributes)
{
    return "<" + kind + attributes + ">" + whole_geometry + "</" + kind + ">";
}

std::string named(const std::string &kind, const std::string &name)
{
    const std::string attributes = " name=\"" + name + '"';
    return kind == "sensor" ? "<sensor" + attributes + " type=\"imu\"/>" : shape(kind, attributes);
}

// The element of the kind begins on line 2.
std::string holding(const std::string &kind, const std::string &attributes)
{
    if(kind == "model")
        return in_sdf("\n<model" + attributes + "><link name=\"base\"/></model>");
    if(kind == "link")
        return in_model("\n<link" + attributes + "/>");
    if(kind == "frame")
        return in_model("\n<frame" + attributes + "/><link name=\"base\"/>");
    if(kind == "joint")
        return in_model("\n<joint type=\"fixed\"" + attributes + "><parent>base</parent><child>tip</child></joint><link name=\"base\"/><link name=\"tip\"/>");
    if(kind == "sensor")
        return in_link("\n<sensor type=\"imu\"" + attributes + "/>");
    return in_link("\n" + shape(kind, attributes));
}

void check_silent(const std::string &text)
{
    CAPTURE(text);
    const sdf_reading out = read_sdf(text);
    CHECK(out.records.empty());
    CHECK_FALSE(out.sink.links.empty());
}

}

TEST_CASE("an absent, an empty and a blank name refuse at the element", "[sdf][name]")
{
    for(const char *kind : {"model", "link", "joint", "frame", "visual", "collision", "sensor"})
        for(const char *attributes : {"", " name=\"\"", " name=\" \t \""})
            check_refused(holding(kind, attributes), diagnostic_code::empty_name, '<' + std::string(kind) + "> carries no name");
}

TEST_CASE("a name used twice among siblings of one kind refuses at the second one", "[sdf][name]")
{
    check_refused(in_model("<link name=\"base\"/>\n<link name=\"base\"/>"), diagnostic_code::duplicate_name, "link name 'base' is declared twice");
    for(const std::string kind : {"visual", "collision", "sensor"})
        check_refused(in_link(named(kind, "a") + "\n" + named(kind, "a")), diagnostic_code::duplicate_name, kind + " name 'a' is declared twice");
    check_refused(in_joint(named("sensor", "a") + "\n" + named("sensor", "a")), diagnostic_code::duplicate_name, "sensor name 'a' is declared twice");
}

TEST_CASE("the links, joints and frames of a model share one set of names", "[sdf][name]")
{
    const std::string base = "<link name=\"base\"/>";
    const std::string tool = "<frame name=\"tool\"/>";
    check_refused(in_model(base + tool + "\n" + tool), diagnostic_code::duplicate_name, "frame name 'tool' is declared twice");
    check_refused(in_model(base + "\n<frame name=\"base\"/>"), diagnostic_code::duplicate_name, "frame name 'base' is already that of a <link>");
    check_refused(in_model(base + tool + "\n<link name=\"tool\"/>"), diagnostic_code::duplicate_name, "link name 'tool' is already that of a <frame>");
    const auto joint       = [](const std::string &name) { return "<joint name=\"" + name + "\" type=\"fixed\"><parent>base</parent><child>tip</child></joint>"; };
    const std::string both = base + "<link name=\"tip\"/>";
    check_refused(in_model(both + "\n" + joint("base")), diagnostic_code::duplicate_name, "joint name 'base' is already that of a <link>");
    check_refused(in_model(both + tool + "\n" + joint("tool")), diagnostic_code::duplicate_name, "joint name 'tool' is already that of a <frame>");
    check_refused(in_model(both + joint("tool") + "\n" + tool), diagnostic_code::duplicate_name, "frame name 'tool' is already that of a <joint>");
    check_refused(in_model(both + joint("a") + "\n" + joint("a")), diagnostic_code::duplicate_name, "joint name 'a' is declared twice");
}

TEST_CASE("a link or a frame may have the name of its model, and a visual that of a frame", "[sdf][name]")
{
    check_silent(in_model("<link name=\"arm\"/>"));
    check_silent(in_model("<link name=\"base\"/><frame name=\"arm\"/>"));
    check_silent(in_model("<link name=\"base\">" + named("visual", "tool") + "</link><frame name=\"tool\"/><frame name=\"Tool\"/>"));
}

TEST_CASE("one name may stand in two kinds, in two links, in a link and two joints, and in another letter case", "[sdf][name]")
{
    check_silent(in_model("<link name=\"arm\">" + named("visual", "arm") + named("collision", "arm") + named("sensor", "arm") + "</link>"));
    check_silent(in_model("<link name=\"a\">" + named("visual", "x") + "</link><link name=\"A\">" + named("visual", "x") + "</link>"));
    check_silent(in_link(named("sensor", "a") + named("sensor", "A") + named("sensor", "a ")));
    const std::string sensor = named("sensor", "arm");
    const auto joint         = [&](const std::string &name, const std::string &child)
    { return "<joint name=\"" + name + "\" type=\"ball\">" + sensor + "<parent>base</parent><child>" + child + "</child></joint>"; };
    check_silent(in_model("<link name=\"base\">" + sensor + "</link>" + joint("a", "x") + joint("b", "y") + "<link name=\"x\">" + sensor + "</link><link name=\"y\"/>"));
}

TEST_CASE("a name the format reserves refuses at the element", "[sdf][name]")
{
    for(const std::string kind : {"model", "link", "joint", "frame", "visual", "collision", "sensor"})
    {
        for(const std::string name : {"world", " world\t", "__model__", "__x__", "____", "_____"})
            check_refused(holding(kind, " name=\"" + name + '"'), diagnostic_code::reserved_frame_name, kind + " name '");
        for(const std::string name : {"arm::hand", "::", "::hand", "arm::", "world::__x__"})
            check_refused(holding(kind, " name=\"" + name + '"'), diagnostic_code::reserved_frame_name, kind + " name '" + name + "' holds '::'");
    }
}

TEST_CASE("a name that only resembles a reserved one passes", "[sdf][name]")
{
    for(const char *kind : {"model", "link", "joint", "frame", "visual", "collision", "sensor"})
        for(const std::string name : {"World", "world_", "my world", "__", "___", "__x", "x__", "_x_", "__x__y", "a:b", ": :", "__root"})
            check_silent(holding(kind, " name=\"" + name + '"'));
}

TEST_CASE("the shape and the plugins of an element do not keep its name from being judged", "[sdf][name]")
{
    const std::string left_out = in_link("\n<visual name=\"world\"><geometry><capsule/></geometry></visual>");
    CHECK(coded(read_sdf(left_out), diagnostic_code::reserved_frame_name) == 1);
    CHECK(read_sdf(left_out).sink.calls.empty());
    const sdf_reading twice = read_sdf(in_model("<link name=\"world\"/>\n<link name=\"world\"/>"));
    CHECK(coded(twice, diagnostic_code::reserved_frame_name) == 2);
    CHECK(coded(twice, diagnostic_code::duplicate_name) == 1);
}

TEST_CASE("the names in a tree that is delivered are not judged", "[sdf][name]")
{
    for(const std::string name : {"world", "arm::lamp", "__x__"})
    {
        const std::string named_so = " name=\"" + name + "\"";
        const std::string sensor   = "<sensor name=\"eye\" type=\"camera\"><camera" + named_so + "/></sensor>";
        const sdf_reading out      = read_sdf(in_link(sensor + "<light type=\"point\"" + named_so + "/><sim:tag" + named_so + "/>"));
        CHECK(out.errors == 0);
        CHECK(coded(out, diagnostic_code::reserved_frame_name) == 0);
        CHECK(out.sink.extensions.size() == 3);
    }
}

TEST_CASE("a sensor without a type refuses at the sensor", "[sdf][name]")
{
    for(const std::string attributes : {"", " type=\"\"", " type=\" \""})
        for(const std::string &text : {in_link("\n<sensor name=\"imu0\"" + attributes + "/>"), in_joint("\n<sensor name=\"imu0\"" + attributes + "/>")})
            check_refused(text, diagnostic_code::missing_required_field, "<sensor name='imu0'>");
}

TEST_CASE("a fault in a name does not hide what the element holds", "[sdf][name]")
{
    const std::string links = "<link>\n" + shape("visual", "") + "</link>\n<link name=\"base\"/>\n<link name=\"base\">\n<sensor/></link>";
    const sdf_reading out   = read_sdf(in_model("\n" + links));
    std::vector<std::int32_t> lines;
    for(const meios::captured_diagnostic &one : out.records)
        lines.push_back(one.loc.line);
    CHECK(lines == std::vector<std::int32_t>{2, 3, 5, 6, 6});
    CHECK(coded(out, diagnostic_code::empty_name) == 3);
    CHECK(coded(out, diagnostic_code::missing_required_field) == 1);
    CHECK(out.sink.calls.empty());
}
