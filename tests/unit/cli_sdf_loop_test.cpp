#include "cli_output_fixture.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <fstream>
#include <utility>
#include <iterator>
#include <filesystem>

using namespace meios;

namespace
{

const std::string four_bar = sdf_fixture("four_bar/four_bar.sdf");

std::string link_named(const std::string &name)
{
    return "<link name=\"" + name + "\"/>";
}

std::string joint_named(const std::string &name, const std::string &parent, const std::string &child, const std::string &type = "fixed", const std::string &body = "")
{
    return "<joint name=\"" + name + "\" type=\"" + type + "\"><parent>" + parent + "</parent><child>" + child + "</child>" + body + "</joint>";
}

std::string model_of(const std::string &content)
{
    return "<sdf version=\"1.12\"><model name=\"m\">" + content + "</model></sdf>";
}

std::string four_bar_marked_at(const std::string &joint)
{
    std::ifstream in(four_bar, std::ios::binary);
    std::string text{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    text.insert(text.find("</joint>", text.find("<joint name=\"" + joint + '"')), "<physics><simbody><must_be_loop_joint>true</must_be_loop_joint></simbody></physics>");
    return text;
}

verb_run ran_verb(const std::string &verb, const std::vector<std::string> &positionals, const std::string &format = "")
{
    cli::verb_context ctx;
    ctx.id                      = verb;
    ctx.positionals             = positionals;
    ctx.value_flags["--name"]   = "out";
    ctx.value_flags["--format"] = format;
    return ran(ctx);
}

}

TEST_CASE("cli_sdf_loop: tree and info show where the four-bar was cut")
{
    for(const auto &[run, wanted] : {std::pair{ran_tree(four_bar), "cli_tree/four_bar.txt"}, std::pair{ran_tree(four_bar, true), "cli_tree/four_bar.dot"},
                                     std::pair{ran_info(four_bar), "cli_info/four_bar.txt"}, std::pair{ran_info(four_bar, "json"), "cli_info/four_bar.json"}})
    {
        CAPTURE(wanted, run.err);
        CHECK(run.code == 0);
        CHECK(run.out == golden(wanted));
    }
}

TEST_CASE("cli_sdf_loop: tree and info show the cut that a mark asks for")
{
    const scratch_tree tree("meios_cli_sdf_loop_mark");
    const std::string marked = tree.write("model.sdf", four_bar_marked_at("world_rocker"));
    CHECK(ran_tree(marked).out == "world\n"
                                  "└─ [world_ground_weld: fixed] ground\n"
                                  "   ├─ [world_driver: revolute] driver\n"
                                  "   │  └─ [driver_coupler: revolute] coupler\n"
                                  "   │     └─ [coupler_rocker: revolute] rocker\n"
                                  "   └─ [world_rocker: revolute] rocker (closes a loop)\n");
    const std::string dot = ran_tree(marked, true).out;
    CHECK(occurrences(dot, "dotted") == 1);
    CHECK(occurrences(dot, "  \"ground\" -> \"rocker\" [label=\"world_rocker: revolute\", style=dotted, color=red];\n") == 1);
    CHECK(ran_info(marked).out.ends_with("\nloop: world_rocker (hinge) between ground and rocker\n"));
    CHECK(ran_info(marked, "json").out.ends_with(",\"loops\":[{\"joint\":\"world_rocker\",\"kind\":\"hinge\",\"parent\":\"ground\",\"child\":\"rocker\"}]}\n"));
}

TEST_CASE("cli_sdf_loop: --root shows a closing joint below its parent link alone")
{
    CHECK(ran_tree(four_bar, false, "rocker").out == "rocker\n");
    CHECK(ran_tree(four_bar, false, "coupler").out == "coupler\n└─ [coupler_rocker: revolute] rocker (closes a loop)\n");
}

TEST_CASE("cli_sdf_loop: joints side by side are drawn once each, and the link below them once")
{
    const scratch_tree tree("meios_cli_sdf_loop_side");
    const std::string document = tree.write("model.sdf", model_of(link_named("a") + link_named("b") + link_named("c") + joint_named("i", "a", "b") + joint_named("j", "a", "b") +
                                                                  joint_named("k", "a", "b") + joint_named("back", "b", "a") + joint_named("on", "b", "c")));
    CHECK(ran_tree(document).out == "a (floating)\n"
                                    "├─ [i: fixed] b\n"
                                    "│  ├─ [on: fixed] c\n"
                                    "│  └─ [back: fixed] a (closes a loop)\n"
                                    "├─ [j: fixed] b (closes a loop)\n"
                                    "└─ [k: fixed] b (closes a loop)\n");
}

TEST_CASE("cli_sdf_loop: a chain of links joined by pairs of joints is drawn with a line for each joint")
{
    const scratch_tree tree("meios_cli_sdf_loop_pairs");
    constexpr std::size_t pairs = 60;
    std::string content         = link_named("x0");
    for(std::size_t at = 0; at < pairs; ++at)
    {
        const std::string from = "x" + std::to_string(at);
        const std::string to   = "x" + std::to_string(at + 1);
        content += link_named(to) + joint_named("one_" + to, from, to) + joint_named("two_" + to, from, to);
    }

    const verb_run run = ran_tree(tree.write("model.sdf", model_of(content)));
    CHECK(run.code == 0);
    CHECK(run.out.starts_with("x0 (floating)\n├─ [one_x1: fixed] x1\n"));
    CHECK(run.out.ends_with("\n└─ [two_x1: fixed] x1 (closes a loop)\n"));
    CHECK(occurrences(run.out, " (closes a loop)\n") == pairs);
    CHECK(occurrences(run.out, "\n") == 1 + 2 * pairs);
}

TEST_CASE("cli_sdf_loop: no name of a closing joint or its links forges a line, a member or an edge")
{
    const scratch_tree tree("meios_cli_sdf_loop_names");
    const std::string forged = "&quot;]&#10;\x1b[31m";
    const std::string a      = "a" + forged;
    const std::string b      = "b" + forged;
    const std::string named  = tree.write("model.sdf", model_of(link_named(a) + link_named(b) + joint_named("i", a, b) + joint_named("j" + forged, a, b)));

    CHECK(ran_tree(named).out == "a\"]??[31m (floating)\n├─ [i: fixed] b\"]??[31m\n└─ [j\"]??[31m: fixed] b\"]??[31m (closes a loop)\n");
    CHECK(ran_info(named).out.ends_with("\nloop: j\"]??[31m (fixed) between a\"]??[31m and b\"]??[31m\n"));
    CHECK(ran_tree(named, true).out.ends_with("  \"a\\\"]\\n[31m\" -> \"b\\\"]\\n[31m\" [label=\"j\\\"]\\n[31m: fixed\", style=dotted, color=red];\n}\n"));
    CHECK(ran_info(named, "json").out.ends_with(",\"loops\":[{\"joint\":\"j\\\"]\\u000a\\u001b[31m\",\"kind\":\"fixed\",\"parent\":\"a\\\"]\\u000a\\u001b[31m\","
                                                "\"child\":\"b\\\"]\\u000a\\u001b[31m\"}]}\n"));
}

TEST_CASE("cli_sdf_loop: info names the kind of each loop, and counts no closing joint in the degrees of freedom")
{
    const scratch_tree tree("meios_cli_sdf_loop_kinds");
    const std::string axis     = "<axis><xyz>0 0 1</xyz></axis>";
    const std::string mimic    = "<axis><xyz>0 0 1</xyz><mimic joint=\"held\"><multiplier>1</multiplier></mimic></axis>";
    const std::string document = tree.write("model.sdf", model_of(link_named("a") + link_named("b") + joint_named("held", "a", "b", "revolute", axis) + joint_named("f", "a", "b") +
                                                                  joint_named("s", "a", "b", "prismatic", mimic) + joint_named("t", "b", "a", "ball") +
                                                                  joint_named("c", "a", "b", "continuous", axis)));
    const std::string text = ran_info(document).out;
    CAPTURE(text);
    CHECK(text.find("\njoints: 5\nmaterials: 0\ntotal_dof: 1\nindependent_dof: 1\n"
                    "joint.ball: 1\njoint.continuous: 1\njoint.fixed: 1\njoint.prismatic: 1\njoint.revolute: 1\n") != std::string::npos);
    CHECK(text.ends_with("\nloop: f (fixed) between a and b\nloop: s (slider) between a and b\nloop: t (ball) between b and a\nloop: c (hinge) between a and b\n"));

    const std::string json = ran_info(document, "json").out;
    CAPTURE(json);
    CHECK(json.find(",\"total_dof\":1,\"independent_dof\":1,") != std::string::npos);
    CHECK(json.ends_with(",\"loops\":[{\"joint\":\"f\",\"kind\":\"fixed\",\"parent\":\"a\",\"child\":\"b\"},{\"joint\":\"s\",\"kind\":\"slider\",\"parent\":\"a\",\"child\":\"b\"},"
                         "{\"joint\":\"t\",\"kind\":\"ball\",\"parent\":\"b\",\"child\":\"a\"},{\"joint\":\"c\",\"kind\":\"hinge\",\"parent\":\"a\",\"child\":\"b\"}]}\n"));
}

TEST_CASE("cli_sdf_loop: info says nothing of loops for a URDF robot, and has an empty array for an SDF model without them")
{
    CHECK(ran_info(sdf_fixture("cli/floating_roots.sdf")).out.find("loop") == std::string::npos);
    CHECK(ran_info(sdf_fixture("cli/floating_roots.sdf"), "json").out.ends_with(",\"loops\":[]}\n"));
    for(const std::string format : {"", "json"})
        CHECK(ran_info(fixture("branched_all_joints.urdf"), format).out.find("loop") == std::string::npos);
}

TEST_CASE("cli_sdf_loop: validate finds a mark that cuts no loop sound, and a second parent without a loop a fault of connectivity")
{
    for(const std::string &sound : {four_bar, sdf_fixture("profile/joint_loop_mark_without_loop.sdf"), sdf_fixture("profile/joint_loop_mark_alone.sdf")})
    {
        CAPTURE(sound);
        const verb_run text = ran_verb("validate", {sound});
        CHECK(text.code == 0);
        CHECK(text.out == "validation: OK (exit 0)\n");
        CHECK(ran_verb("validate", {sound}, "json").out == "{\"status\":\"ok\",\"exit_code\":0,\"classes\":[]}\n");
    }
    const verb_run refused = ran_verb("validate", {sdf_fixture("profile/joint_second_parent.sdf")});
    CHECK(refused.code == 2);
    CHECK(refused.out.starts_with("validation: FAIL (exit 2)\n[2] connectivity:\n  - "));
    CHECK(occurrences(refused.out, "closes no loop that could be cut there") == 1);
}

TEST_CASE("cli_sdf_loop: the other verbs answer for a model with loops as for any SDF document")
{
    const scratch_tree tree("meios_cli_sdf_loop_verbs");
    CHECK(ran_verb("deps", {four_bar}).code == 0);
    CHECK(ran_verb("args", {four_bar}).code == 0);
    const verb_run resolved = ran_verb("resolve", {four_bar, "LICENSE.TXT"});
    CHECK(resolved.code == 0);
    CHECK(resolved.out == std::filesystem::canonical(sdf_fixture("four_bar/LICENSE.TXT")).string() + "\n");
    for(const std::string verb : {"flatten", "bundle"})
    {
        const verb_run refused = ran_verb(verb, {four_bar});
        CHECK(refused.code == 1);
        CHECK(refused.out.empty());
        CHECK(occurrences(refused.err, "[error] (unsupported_construct) " + verb + " writes URDF") == 1);
        CHECK(std::filesystem::is_empty(tree.path("")));
    }
}
