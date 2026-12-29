#include "sdf_tree.h"
#include "sdf_fixture.h"
#include "sdf_refused.h"
#include "sdf_placement.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>

using meios::diagnostic_code;

namespace
{

const std::string ends  = "<parent>base</parent><child>arm</child>";
const std::string links = "<link name=\"base\"/><link name=\"arm\"/>";

std::string joint(const std::string &body, const std::string &attributes = " name=\"elbow\" type=\"fixed\"")
{
    return "<joint" + attributes + ">" + body + "</joint>";
}

}

TEST_CASE("the joints arrive after the links, in document order and whole", "[sdf][joint]")
{
    const std::string wrist =
            "<joint name=\"wrist\" type=\" fixed \">\n<child>\n hand </child><parent>arm</parent><pose degrees=\"true\" relative_to=\"base\">1 2 3 0 0 90</pose></joint>";
    const sdf_reading out = read_sdf(in_model('\n' + wrist + links + "<sim:tag/>\n" + joint(ends) + "<link name=\"hand\"/>"));
    CHECK(out.records.empty());
    CHECK(out.sink.calls == std::vector<std::string>{"robot arm", "link base", "link arm", "link hand", "joint wrist", "joint elbow", "extension tag", "finish"});
    REQUIRE(out.sink.joints.size() == 2);
    const meios::joint<double> &one = out.sink.joints.front();
    CHECK(one.kind == meios::joint_kind::fixed);
    CHECK(one.parent == "arm");
    CHECK(one.child == "hand");
    CHECK(spot(one.origin_loc.value()) == "2:2");
    CHECK(one.origin.translation.y == 2.0);
    REQUIRE(one.authored);
    CHECK(one.authored->relative_to == "base");
    CHECK(one.authored->degrees);
    CHECK_FALSE((one.limits || one.couple || one.dyn || one.safety || one.calib || one.closes_loop));
    CHECK((one.axis.x == 0.0 && one.axis.y == 0.0 && one.axis.z == 0.0));
    CHECK_FALSE(out.sink.joints.back().authored);
    check_identity(out.sink.joints.back().origin);
}

TEST_CASE("the frames of the joints arrive between those of the links and the named ones", "[sdf][joint]")
{
    const sdf_reading out = read_sdf(in_model("<frame name=\"tool\" attached_to=\"elbow\"/>\n" + joint(ends) + links));
    std::vector<std::string> found;
    for(const meios::frame<double> &one : out.sink.frames)
        found.push_back(one.name + " in " + one.body);
    CHECK(found == std::vector<std::string>{"__model__ in base", "base in base", "arm in arm", "elbow in arm", "tool in arm"});
    CHECK(out.sink.frames.at(3).kind == meios::frame_kind::joint);
    CHECK(spot(out.sink.frames.at(3).origin_loc.value()) == "2:2");
}

TEST_CASE("an end may be a frame, another joint or the model, and arrives as the link it leads to", "[sdf][joint]")
{
    const std::string wrist = "<joint name=\"wrist\" type=\"fixed\"><parent>elbow</parent><child>tool</child></joint>";
    const sdf_reading out =
            read_sdf(in_model(links + "<link name=\"hand\"/><frame name=\"tool\" attached_to=\"hand\"/>" + joint("<parent>__model__</parent><child>arm</child>") + wrist));
    REQUIRE(out.records.empty());
    REQUIRE(out.sink.joints.size() == 2);
    CHECK(out.sink.joints.front().parent == "base");
    CHECK(out.sink.joints.back().parent == "arm");
    CHECK(out.sink.joints.back().child == "hand");
}

TEST_CASE("only a link that is no child of a joint is warned about", "[sdf][joint]")
{
    const sdf_reading out = read_sdf(in_model(links + "<link name=\"free\"/>" + joint(ends)));
    REQUIRE(out.free_roots.size() == 2);
    CHECK(out.free_roots.front().message.find("'base'") != std::string::npos);
    CHECK(out.free_roots.back().message.find("'free'") != std::string::npos);
}

TEST_CASE("a joint is no canonical link", "[sdf][joint]")
{
    const std::string text = in_sdf("<model name=\"robot\"\n canonical_link=\"elbow\">" + links + joint(ends) + "</model>");
    check_refused(text, diagnostic_code::unknown_frame, "'canonical_link'");
    CHECK(spot(read_sdf(text).records.at(0).loc) == spot(text, "elbow\">"));
}

TEST_CASE("every type of joint but the fixed one is refused by its name, and nothing in it is reported", "[sdf][joint]")
{
    for(const std::string type : {"continuous", "revolute", "gearbox", "revolute2", "prismatic", "ball", "screw", "universal", " ball\t"})
        check_refused(in_model(links + "\n" + joint(ends + "\n<axis/>\n<sensor/><gravty/>", " name=\"elbow\" type=\"" + type + '"')), diagnostic_code::unsupported_construct,
                      "'" + type.substr(type.find_first_not_of(' '), type.find('\t') - type.find_first_not_of(' ')) + "'");
}

TEST_CASE("a joint without a type, or with one the format does not have, is refused", "[sdf][joint]")
{
    for(const std::string type : {"", " type=\"\"", " type=\" \""})
        check_refused(in_model(links + "\n" + joint(ends, " name=\"elbow\"" + type)), diagnostic_code::missing_joint_type, "<joint name='elbow'>");
    for(const std::string type : {"Fixed", "FIXED", "floating", "planar", "hinge", "fixed ball"})
        check_refused(in_model(links + "\n" + joint(ends, " name=\"elbow\" type=\"" + type + '"')), diagnostic_code::unknown_joint_type, "'" + type + "'");
}

TEST_CASE("an end that is not written is refused at the joint", "[sdf][joint]")
{
    for(const std::string body : {"<child>arm</child>", "<parent/><child>arm</child>", "<parent> </parent><child>arm</child>"})
        check_refused(in_model(links + "\n" + joint(body)), diagnostic_code::missing_required_field, "<parent>");
    for(const std::string body : {"<parent>base</parent>", "<parent>base</parent>\n<child/>", "<parent>base</parent>\n<child><!-- arm --></child>"})
        check_refused(in_model(links + "\n" + joint(body)), diagnostic_code::missing_required_field, "<child>");
}

TEST_CASE("an end that names no frame, is in pieces or is the world is refused at its element", "[sdf][joint]")
{
    const std::string whole = "<parent>base</parent>";
    for(const std::string name : {"hand", "Arm", "robot::arm", "arm base"})
    {
        check_refused(in_model(links + joint("<child>arm</child>\n<parent>" + name + "</parent>")), diagnostic_code::unknown_frame, "<parent> of <joint name='elbow'>");
        check_refused(in_model(links + joint(whole + "\n<child>" + name + "</child>")), diagnostic_code::unknown_frame, "'" + name + "'");
    }
    for(const std::string split : {"<sim:x/>", "<?note?>", "<?child?>"})
        check_refused(in_model(links + joint(whole + "\n<child>a" + split + "rm</child>")), diagnostic_code::unknown_frame, "in pieces");
    check_refused(in_model(links + joint(whole + "\n<child> world </child>")), diagnostic_code::unsupported_construct, "<child> of <joint name='elbow'> is the world");
    check_refused(in_model(links + joint("<child>arm</child>\n<parent>world</parent>")), diagnostic_code::unsupported_construct, "<parent> of <joint name='elbow'> is the world");
}

TEST_CASE("the unknown names of joints, poses and frames are reported in document order", "[sdf][joint]")
{
    const std::string text = joint("\n<child>none</child>\n<pose relative_to=\"none\"/>\n<parent>none</parent>") + "\n<link name=\"base\"><pose relative_to=\"none\"/></link>";
    const sdf_reading out  = read_sdf(in_model(text));
    REQUIRE(out.records.size() == 4);
    CHECK(coded(out, diagnostic_code::unknown_frame) == 4);
    for(std::size_t at = 0; at < 4; ++at)
        CHECK(out.records[at].loc.line == static_cast<std::int32_t>(at) + 2);
}

TEST_CASE("valid SDF in a joint that is not read yet refuses, also where it says nothing", "[sdf][joint]")
{
    for(const std::string name : {"gearbox_ratio", "gearbox_reference_body", "thread_pitch", "screw_thread_pitch", "axis", "axis2", "physics", "sensor"})
        check_refused(in_model(links + joint(ends + "\n<" + name + "/>")), diagnostic_code::unsupported_construct, "<" + name + "> under <joint>");
    check_refused(in_model(links + joint(ends + "\n<gearbox_ratio>1.0</gearbox_ratio>")), diagnostic_code::unsupported_construct, "<gearbox_ratio>");
    check_refused(in_model(links + joint(ends + "\n<sensor name=\"ft\" type=\"force_torque\"/>")), diagnostic_code::unsupported_construct, "<sensor name='ft'>");
}

TEST_CASE("foreign content of a joint arrives with the joint as its owner", "[sdf][joint]")
{
    const std::string body = "<sim:tag/><parent>base<sim:note/></parent><child>arm</child><pose sim:unit=\"m\"/>";
    const sdf_reading out  = read_sdf(in_model(links + joint(body, " name=\"elbow\" type=\"fixed\" sim:grade=\"a\"")));
    CHECK(out.records.empty());
    CHECK(placed(out) == std::vector<std::string>{"grade @ joint:elbow:0:", "tag @ joint:elbow:0:", "note @ joint:elbow:0:parent", "unit @ joint:elbow:0:pose"});
}
