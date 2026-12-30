#include "cli_output_fixture.h"

#include "verbs/tree.h"
#include "verbs/label_escape.h"

#include "meios/model/model.h"

#include "meios/records/link.h"
#include "meios/records/floating_root.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

using namespace meios;

namespace
{

void require_refused(const verb_run &run, const std::string &code)
{
    CAPTURE(code, run.err);
    CHECK(run.code == 1);
    CHECK(run.out.empty());
    CHECK(occurrences(run.err, "(" + code + ")") == 1);
}

model<double> one_floating(const std::string &name)
{
    model<double> robot;
    robot.links.push_back(meios::link<double>{.name = name});
    robot.floating_roots.push_back(floating_root<double>{.link = name});
    return robot;
}

const std::string empty_robot = "<sdf version=\"1.12\"><model name=\"m\"><link name=\"base\"/></model></sdf>";

}

TEST_CASE("cli_sdf: tree marks each floating root and not the world")
{
    const verb_run text = ran_tree(sdf_fixture("cli/floating_roots.sdf"));
    CHECK(text.code == 0);
    CHECK(text.err.find("[warn]") == std::string::npos);
    CHECK(text.out == golden("cli_tree/floating_roots.txt"));

    const verb_run dot = ran_tree(sdf_fixture("cli/floating_roots.sdf"), true);
    CHECK(dot.code == 0);
    CHECK(dot.out == golden("cli_tree/floating_roots.dot"));
}

TEST_CASE("cli_sdf: --root marks a floating root and no link that a joint holds")
{
    CHECK(ran_tree(sdf_fixture("cli/floating_roots.sdf"), false, "cart").out == "cart (floating)\n");
    CHECK(ran_tree(sdf_fixture("cli/floating_roots.sdf"), false, "arm").out == "arm\n└─ [wrist: fixed] hand\n");
    CHECK(ran_tree(sdf_fixture("cli/floating_roots.sdf"), false, "lamp").out == "lamp\n");
}

TEST_CASE("cli_sdf: the name of a floating root is escaped beside its mark")
{
    const model<double> robot = one_floating("evil\"\n\x1b[31m");
    CHECK(cli::render_ascii(robot, cli::child_map(1), {0}) == "evil\"??" "[31m (floating)\n");
    CHECK(cli::render_dot(robot) == "digraph robot {\n  \"evil\\\"\\n[31m\" [label=\"evil\\\"\\n[31m (floating)\"];\n}\n");
}

TEST_CASE("cli_sdf: a control beyond ASCII in a name does not reach the output, and other letters do")
{
    const scratch_tree tree("meios_cli_sdf_controls");
    const std::string document = tree.write("controls.sdf", "<sdf version=\"1.12\"><model name=\"m&#x9b;2J\"><link name=\"a&#x9b;31m&#x85;&#x2028;\xc3\xa6\xe2\x82\xac\"/></model></sdf>");
    CHECK(ran_tree(document).out == "a?31m??\xc3\xa6\xe2\x82\xac (floating)\n");
    CHECK(ran_tree(document, true).out == "digraph robot {\n  \"a31m\xc3\xa6\xe2\x82\xac\" [label=\"a31m\xc3\xa6\xe2\x82\xac (floating)\"];\n}\n");
    const std::string info = ran_info(document).out;
    CHECK(info.starts_with("name: m?2J\n"));
    CHECK(info.find("floating_root: a?31m??\xc3\xa6\xe2\x82\xac at ") != std::string::npos);
}

TEST_CASE("cli_sdf: a stray byte is replaced up to 0x9F and kept above")
{
    CHECK(cli::escape_ascii("a\x9b" "b\xe6") == "a?b\xe6");
    CHECK(cli::escape_dot("a\x9b" "b\xe6") == "ab\xe6");
}

TEST_CASE("cli_sdf: a joint of the kind floating marks no link of a URDF robot")
{
    for(const bool dot : {false, true})
    {
        const std::string drawn = ran_tree(fixture("branched_all_joints.urdf"), dot).out;
        CHECK(drawn.find("floating") != std::string::npos);
        CHECK(drawn.find("(floating)") == std::string::npos);
    }
}

TEST_CASE("cli_sdf: the root element decides the format, whatever the file is called")
{
    const scratch_tree tree("meios_cli_sdf_format");
    const std::vector<std::string> before{"", "<?xml version=\"1.0\"?>\n<!-- a comment -->\n", "<?robot kind=\"arm\"?>", "<!DOCTYPE sdf>\n"};
    for(const std::string &one : before)
    {
        CAPTURE(one);
        CHECK(ran_tree(tree.write("robot.urdf", one + empty_robot)).out == "base (floating)\n");
    }
}

TEST_CASE("cli_sdf: a file that is no SDF document fails as a URDF document does")
{
    const scratch_tree tree("meios_cli_sdf_other");
    const verb_run torn = ran_tree(fixture("malformed_xml.urdf"));
    require_refused(torn, "xml_parse_error");
    CHECK(torn.err.find("urdf parse error: Start-end tags mismatch") != std::string::npos);
    require_refused(ran_tree(fixture("this_file_does_not_exist.sdf")), "cannot_open");
    require_refused(ran_tree(tree.write("launch.sdf", "<launch/>")), "non_robot_root");
    require_refused(ran_tree(tree.write("bound.sdf", "<s:sdf xmlns:s=\"urn:s\" version=\"1.12\"/>")), "non_robot_root");
}

TEST_CASE("cli_sdf: a torn SDF document is reported as SDF, where it is torn")
{
    const scratch_tree tree("meios_cli_sdf_torn");
    const verb_run torn = ran_tree(tree.write("torn.sdf", "<sdf version=\"1.12\">\n<model name=\"m\">\n<link name=\"base\">\n</model></sdf>"));
    require_refused(torn, "xml_parse_error");
    CHECK(torn.err.find("torn.sdf:4:") != std::string::npos);
    CHECK(torn.err.find("sdf parse error: Start-end tags mismatch") != std::string::npos);
    CHECK(torn.err.find("urdf") == std::string::npos);
}

TEST_CASE("cli_sdf: a plugin refuses the document")
{
    require_refused(ran_tree(sdf_fixture("profile/plugin_in_model.sdf")), "plugin_refused");
}
