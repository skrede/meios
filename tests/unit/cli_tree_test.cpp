#include "cli_verbs_fixture.h"

#include "verbs/verbs.h"
#include "verbs/tree.h"
#include "verbs/verb_frontend.h"

#include "meios/model/model.h"

#include "meios/records/link.h"
#include "meios/records/joint.h"

#include "meios/diagnostic/diagnostic_code.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <fstream>
#include <sstream>
#include <algorithm>
#include <filesystem>

using namespace meios;
using meios::cli::verb_context;

namespace
{

std::string read_golden(const std::string &relative)
{
    std::ifstream in(std::filesystem::path(MEIOS_GOLDEN_DIR) / relative, std::ios::binary);
    std::ostringstream buffer;
    buffer << in.rdbuf();
    return buffer.str();
}

std::string run_tree_on(const std::string &file, bool dot)
{
    verb_context ctx;
    ctx.id                  = "tree";
    ctx.positionals         = {file};
    ctx.bool_flags["--dot"] = dot;
    cout_capture out;
    REQUIRE(cli::run_verb(ctx) == 0);
    return out.str();
}

struct tree_run
{
    int code;
    std::string out;
};

tree_run run_tree_root(const std::string &file, const std::string &root)
{
    verb_context ctx;
    ctx.id                    = "tree";
    ctx.positionals           = {file};
    ctx.value_flags["--root"] = root;
    cout_capture out;
    const int code = cli::run_verb(ctx);
    return {code, out.str()};
}

std::size_t line_count(const std::string &text)
{
    return static_cast<std::size_t>(std::count(text.begin(), text.end(), '\n'));
}

model<double> two_links_joined_by(joint_kind kind, bool closes_loop)
{
    model<double> robot;
    // Qualified: under `using namespace meios;` an unqualified `link` is ambiguous with POSIX ::link (unistd.h)
    // on gcc/Linux.
    robot.links.push_back(meios::link<double>{ .name = "a" });
    robot.links.push_back(meios::link<double>{ .name = "b" });
    joint<double> edge{};
    edge.name        = "j";
    edge.kind        = kind;
    edge.parent      = "a";
    edge.child       = "b";
    edge.closes_loop = closes_loop;
    robot.joints.push_back(edge);
    return robot;
}

}

TEST_CASE("cli_tree: the branched fixture renders every branch to the ASCII golden")
{
    const std::string rendered = run_tree_on(fixture("branched_all_joints.urdf"), false);
    REQUIRE(rendered == read_golden("cli_tree/branched.txt"));
    REQUIRE(rendered.find("├─ ") != std::string::npos);
    REQUIRE(rendered.find("└─ ") != std::string::npos);
}

TEST_CASE("cli_tree: both branches of a link render, not a single chain")
{
    const std::string rendered = run_tree_on(fixture("branched_all_joints.urdf"), false);
    REQUIRE(rendered.find("arm") != std::string::npos);
    REQUIRE(rendered.find("slider") != std::string::npos);
    REQUIRE(rendered.find("free_body") != std::string::npos);
    REQUIRE(rendered.find("plane_body") != std::string::npos);
}

TEST_CASE("cli_tree: --root renders only the subtree rooted at the named link")
{
    const std::string full = run_tree_on(fixture("branched_all_joints.urdf"), false);
    const tree_run sub     = run_tree_root(fixture("branched_all_joints.urdf"), "torso");
    REQUIRE(sub.code == 0);
    REQUIRE(sub.out.find("arm") != std::string::npos);
    REQUIRE(sub.out.find("slider") != std::string::npos);
    REQUIRE(sub.out.find("free_body") == std::string::npos);
    REQUIRE(sub.out.find("plane_body") == std::string::npos);
    REQUIRE(line_count(sub.out) < line_count(full));
}

TEST_CASE("cli_tree: an unknown --root link exits nonzero and renders nothing")
{
    const tree_run sub = run_tree_root(fixture("branched_all_joints.urdf"), "no_such_link");
    REQUIRE(sub.code != 0);
    REQUIRE(sub.out.empty());
}

TEST_CASE("cli_tree: --dot matches the golden with movable and fixed styled distinctly")
{
    const std::string rendered = run_tree_on(fixture("branched_all_joints.urdf"), true);
    REQUIRE(rendered == read_golden("cli_tree/branched.dot"));
    REQUIRE(rendered.find("revolute\", style=solid") != std::string::npos);
    REQUIRE(rendered.find("fixed\", style=dashed") != std::string::npos);
    REQUIRE(rendered.find("floating\", style=solid") != std::string::npos);
    REQUIRE(rendered.find("planar\", style=solid") != std::string::npos);
}

TEST_CASE("cli_tree: a loop-closure edge is styled distinctly")
{
    const std::string dot = cli::render_dot(two_links_joined_by(joint_kind::fixed, true));
    REQUIRE(dot.find("style=dotted") != std::string::npos);
    REQUIRE(dot.find("color=red") != std::string::npos);
}

TEST_CASE("cli_tree: a ball joint is drawn as a movable joint in DOT output")
{
    const std::string dot = cli::render_dot(two_links_joined_by(joint_kind::ball, false));
    REQUIRE(dot.find("ball\", style=solid") != std::string::npos);
    REQUIRE(dot.find("style=dashed") == std::string::npos);
}

TEST_CASE("cli_tree: tree exits nonzero and prints each failure's typed code exactly once")
{
    // No topology-error row: run_tree loads under topology_policy::warn, so a cyclic URDF loads and exits zero
    // by design.
    struct row
    {
        std::string file;
        diagnostic_code code;
    };
    const std::vector<row> rows = {
            {fixture("malformed_xml.urdf"), diagnostic_code::xml_parse_error},
            {fixture("this_file_does_not_exist.urdf"), diagnostic_code::cannot_open},
            {fixture("undefined_property.xacro"), diagnostic_code::undefined_property},
    };

    for(const row &r : rows)
    {
        verb_context ctx;
        ctx.id          = "tree";
        ctx.positionals = {r.file};
        cerr_capture err;
        const int code          = cli::run_verb(ctx);
        const std::string token = "(" + std::string(to_string(r.code)) + ")";
        REQUIRE(code != 0);
        REQUIRE(occurrences(err.str(), token) == 1);
    }
}

TEST_CASE("cli_tree: a hostile link name is escaped in DOT output")
{
    const std::string dot = run_tree_on(fixture("hostile_name.urdf"), true);
    REQUIRE(dot.find("evil\\\"") != std::string::npos);
    REQUIRE(dot.find("system(\\n)") != std::string::npos);
    REQUIRE(dot.find("evil\"") == std::string::npos);
    REQUIRE(dot.find("system(\n)") == std::string::npos);
}

TEST_CASE("cli_tree: a hostile link name is sanitized in ASCII output")
{
    const std::string ascii = run_tree_on(fixture("hostile_name.urdf"), false);
    REQUIRE(ascii.find("system(\n)") == std::string::npos);
    REQUIRE(ascii.find("system(?)") != std::string::npos);
}
