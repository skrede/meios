#include "cli_verbs_fixture.h"

#include "verbs/verbs.h"
#include "verbs/validate.h"
#include "verbs/verb_frontend.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <string_view>

using namespace meios;
using meios::cli::verb_context;

namespace
{

struct answer
{
    int code;
    std::string out;
    std::string err;
};

answer run(const verb_context &ctx)
{
    cout_capture out;
    cerr_capture err;
    const int code = cli::run_verb(ctx);
    return answer{code, out.str(), err.str()};
}

verb_context verb_over(const std::string &verb, const std::string &document)
{
    verb_context ctx;
    ctx.id          = verb;
    ctx.positionals = {document};
    return ctx;
}

// The first mesh resolves beside the document and the second names a file that does not exist.
std::string one_mesh_unresolved(const scratch_tree &tree)
{
    tree.write("here.stl", "solid m\nendsolid m\n");
    const std::string a = "<link name=\"a\"><visual><geometry><mesh filename=\"here.stl\"/></geometry></visual></link>";
    const std::string b = "<link name=\"b\"><visual><geometry><mesh filename=\"gone.stl\"/></geometry></visual></link>";
    const std::string j = "<joint name=\"j\" type=\"fixed\"><parent link=\"a\"/><child link=\"b\"/></joint>";
    return tree.write("doc.urdf", "<robot name=\"r\">" + a + b + j + "</robot>");
}

bool has_line(const std::string &printed, const std::string &line)
{
    return ("\n" + printed).find("\n" + line + "\n") != std::string::npos;
}

}

TEST_CASE("cli_exit_rule: tree over a description that fails to load exits 1, draws nothing and reports once")
{
    const answer got = run(verb_over("tree", fixture("malformed_xml.urdf")));
    REQUIRE(got.code == 1);
    REQUIRE(got.out.empty());
    REQUIRE(occurrences(got.err, "(xml_parse_error)") == 1);
}

TEST_CASE("cli_exit_rule: tree over a cyclic description keeps the cycle a warning under its lowered topology policy")
{
    const answer got = run(verb_over("tree", fixture("cycle.urdf")));
    REQUIRE(got.code == 0);
    REQUIRE(occurrences(got.err, "(no_root_cycle)") == 1);
    REQUIRE(occurrences(got.err, "[error]") == 0);
}

TEST_CASE("cli_exit_rule: tree over an unresolved mesh warns, exits 0 and draws the kinematic tree")
{
    const scratch_tree tree("meios_cli_exit_report_tree_mesh");
    const answer got = run(verb_over("tree", one_mesh_unresolved(tree)));
    REQUIRE(got.code == 0);
    REQUIRE(got.out == "a\n└─ [j: fixed] b\n");
    REQUIRE(occurrences(got.err, "(unresolved_asset)") == 1);
    REQUIRE(occurrences(got.err, "[warn]") >= 1);
    REQUIRE(occurrences(got.err, "[error]") == 0);
}

TEST_CASE("cli_exit_rule: tree --root naming a link the model lacks exits nonzero and draws nothing")
{
    verb_context ctx          = verb_over("tree", fixture("branched_all_joints.urdf"));
    ctx.value_flags["--root"] = "no_such_link";
    const answer got          = run(ctx);
    REQUIRE(got.code != 0);
    REQUIRE(got.out.empty());
    REQUIRE(occurrences(got.err, "unknown link: no_such_link") == 1);
}

TEST_CASE("cli_exit_rule: info over an unresolved mesh warns, exits 0 and reports the mesh")
{
    const scratch_tree tree("meios_cli_exit_report_info_mesh");
    const answer got = run(verb_over("info", one_mesh_unresolved(tree)));
    REQUIRE(got.code == 0);
    REQUIRE(has_line(got.out, "mesh: gone.stl"));
    REQUIRE(has_line(got.out, "links: 2"));
    REQUIRE(occurrences(got.err, "(unresolved_asset)") == 1);
    REQUIRE(occurrences(got.err, "[error]") == 0);
}

TEST_CASE("cli_exit_rule: info over a description that fails to load exits 1 and reports nothing")
{
    for(const std::string_view format : {"", "json"})
    {
        INFO(format);
        verb_context ctx = verb_over("info", fixture("cycle.urdf"));
        if(!format.empty())
            ctx.value_flags["--format"] = std::string(format);
        const answer got = run(ctx);
        REQUIRE(got.code == 1);
        REQUIRE(got.out.empty());
        REQUIRE(occurrences(got.err, "(no_root_cycle)") == 1);
    }
}

TEST_CASE("cli_exit_rule: info with an unknown --format keeps exit 2 and reports nothing")
{
    verb_context ctx            = verb_over("info", fixture("branched_all_joints.urdf"));
    ctx.value_flags["--format"] = "bogus";
    const answer got            = run(ctx);
    REQUIRE(got.code == 2);
    REQUIRE(got.out.empty());
    REQUIRE(occurrences(got.err, "unknown --format value: bogus") == 1);
}

TEST_CASE("cli_exit_rule: validate keeps each graded code and prints its full report in text and in JSON")
{
    struct grade
    {
        std::string file;
        int code;
    };
    const std::vector<grade> grades = {
            {fixture("branched_all_joints.urdf"), 0},
            {fixture("dup_attr.urdf"), 1},
            {fixture("no_such_document.urdf"), 1},
            {fixture("multi_root.urdf"), 2},
            {fixture("cycle.urdf"), 2},
            {fixture("unsupported_xacro.xacro"), 4},
    };
    for(const grade &g : grades)
    {
        INFO(g.file);
        const cli::validation_report report = cli::classify(g.file, {});
        for(const std::string_view format : {"", "json"})
        {
            INFO(format);
            verb_context ctx = verb_over("validate", g.file);
            if(!format.empty())
                ctx.value_flags["--format"] = std::string(format);
            const answer got = run(ctx);
            REQUIRE(got.code == g.code);
            REQUIRE(got.out == (format.empty() ? cli::format_text(report) : cli::format_json(report)));
            REQUIRE_FALSE(got.out.empty());
        }
    }
}
