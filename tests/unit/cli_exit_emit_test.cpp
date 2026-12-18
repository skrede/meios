#include "cli_verbs_fixture.h"

#include "verbs/verbs.h"
#include "verbs/verb_frontend.h"
#include "verbs/register_scanners.h"

#include <meios/bundle/scanner_registry.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <utility>
#include <filesystem>
#include <string_view>

using namespace meios;
using meios::cli::verb_context;

namespace
{

constexpr std::string_view stl_body = "solid m\nendsolid m\n";

std::string mesh_link(const std::string &name, const std::string &mesh)
{
    return "<link name=\"" + name + "\"><visual><geometry><mesh filename=\"" + mesh + "\"/></geometry></visual></link>";
}

std::string two_meshes(const std::string &first, const std::string &second)
{
    return "<robot name=\"r\">" + mesh_link("a", first) + mesh_link("b", second) + "<joint name=\"j\" type=\"fixed\"><parent link=\"a\"/><child link=\"b\"/></joint></robot>";
}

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

verb_context verb_over(const std::string &verb, const std::string &document, std::vector<std::string> roots = {})
{
    verb_context ctx;
    ctx.id                    = verb;
    ctx.positionals           = {document};
    ctx.package_paths         = std::move(roots);
    ctx.value_flags["--name"] = "emitted";
    return ctx;
}

verb_context flatten_under(const std::string &policy, const scratch_tree &tree, const std::string &link)
{
    const std::string robot          = "<robot name=\"r\" xmlns:xacro=\"http://www.ros.org/wiki/xacro\"><link name=\"" + link + "\"/></robot>";
    verb_context ctx                 = verb_over("flatten", tree.write("doc.xacro", robot));
    ctx.value_flags["--eval-policy"] = policy;
    return ctx;
}

bool obj_scanner_linked()
{
    scanner_registry registry;
    cli::register_scanners(registry);
    return registry.contains("obj");
}

// The second package://p mesh exists only under the second root, so the two lookups land in two roots that both
// claim p.
std::string claimed_twice(const scratch_tree &tree)
{
    tree.write("A/p/a.stl", stl_body);
    tree.write("B/p/b.stl", stl_body);
    return tree.write("doc.urdf", two_meshes("package://p/a.stl", "package://p/b.stl"));
}

std::string unresolved_child(const scratch_tree &tree)
{
    tree.write("here.stl", stl_body);
    tree.write("part.obj", "mtllib gone.mtl\nv 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n");
    return tree.write("doc.urdf", two_meshes("here.stl", "part.obj"));
}

}

TEST_CASE("cli_exit_rule: deps and bundle over a mesh whose material library does not resolve exit 1 and say why")
{
    if(!obj_scanner_linked())
        SKIP("the obj scanner is not linked into the command line");
    for(const std::string verb : {"deps", "bundle"})
    {
        INFO(verb);
        const scratch_tree tree("meios_cli_exit_emit_child_" + verb);
        const answer got = run(verb_over(verb, unresolved_child(tree)));
        REQUIRE(got.code == 1);
        REQUIRE(got.out.empty());
        REQUIRE(occurrences(got.err, "(unresolved_asset)") >= 1);
        REQUIRE(occurrences(got.err, "[error]") == 1);
    }
}

TEST_CASE("cli_exit_rule: deps and bundle over a package two roots claim exit 1 with the record once")
{
    for(const std::string verb : {"deps", "bundle"})
    {
        INFO(verb);
        const scratch_tree tree("meios_cli_exit_emit_claimed_" + verb);
        const std::string doc = claimed_twice(tree);
        const answer got      = run(verb_over(verb, doc, {tree.path("A"), tree.path("B")}));
        REQUIRE(got.code == 1);
        REQUIRE(got.out.empty());
        REQUIRE(occurrences(got.err, "claimed by two distinct source roots") == 1);
        REQUIRE(occurrences(got.err, "[error]") == 1);
    }
}

TEST_CASE("cli_exit_rule: deps over a mesh no root serves exits 1 and prints nothing")
{
    const scratch_tree tree("meios_cli_exit_emit_deps_unserved");
    tree.write("here.stl", stl_body);
    const answer got = run(verb_over("deps", tree.write("doc.urdf", two_meshes("here.stl", "package://nopkg/gone.stl"))));
    REQUIRE(got.code == 1);
    REQUIRE(got.out.empty());
    REQUIRE(occurrences(got.err, "(unresolved_asset)") == 1);
}

TEST_CASE("cli_exit_rule: deps over meshes that all resolve lists each entry and exits 0")
{
    const scratch_tree tree("meios_cli_exit_emit_deps_resolved");
    tree.write("one.stl", stl_body);
    tree.write("two.stl", stl_body);
    const answer got = run(verb_over("deps", tree.write("doc.urdf", two_meshes("one.stl", "two.stl"))));
    REQUIRE(got.code == 0);
    REQUIRE(occurrences(got.out, "\n") == 2);
    REQUIRE(got.out.find("one.stl\n") < got.out.find("two.stl\n"));
    REQUIRE(got.out.find("two.stl\n") != std::string::npos);
    REQUIRE(occurrences(got.err, "[error]") == 0);
}

TEST_CASE("cli_exit_rule: flatten over a valid description keeps its code and its document")
{
    const answer got = run(verb_over("flatten", fixture("test-desc.urdf")));
    REQUIRE(got.code == 0);
    REQUIRE(got.out ==
            "<?xml version=\"1.0\"?>\n<robot name=\"test\">\n  <link name=\"base_link\">\n    <visual>\n"
            "      <origin xyz=\"0.0 0.0 0.0\" rpy=\"0.0 0.0 0.0\" />\n      <geometry>\n"
            "        <cylinder radius=\"0.2\" length=\"0.6\" />\n      </geometry>\n    </visual>\n  </link>\n</robot>\n");
    REQUIRE(occurrences(got.err, "[warn]") == 1);
}

TEST_CASE("cli_exit_rule: flatten under a warning policy keeps an unsupported construct as a warning")
{
    const scratch_tree tree("meios_cli_exit_emit_flatten_warn");
    const answer got = run(flatten_under("warn", tree, "probe_${'a'.upper()}"));
    REQUIRE(got.code == 0);
    REQUIRE(got.out.find("<robot") != std::string::npos);
    REQUIRE(occurrences(got.err, "[warn]") >= 1);
    REQUIRE(occurrences(got.err, "[error]") == 0);
}

TEST_CASE("cli_exit_rule: flatten refuses a malformed expression under the skipping policy and prints nothing")
{
    const scratch_tree tree("meios_cli_exit_emit_flatten_skip");
    const answer got = run(flatten_under("skip", tree, "l${1 if True else 2 3}"));
    REQUIRE(got.code == 1);
    REQUIRE(got.out.empty());
    REQUIRE(occurrences(got.err, "[error]") == 1);
}

TEST_CASE("cli_exit_rule: flatten over a mesh that does not resolve exits 1 and prints nothing")
{
    const scratch_tree tree("meios_cli_exit_emit_flatten_unserved");
    tree.write("here.stl", stl_body);
    const answer got = run(verb_over("flatten", tree.write("doc.urdf", two_meshes("here.stl", "gone.stl"))));
    REQUIRE(got.code == 1);
    REQUIRE(got.out.empty());
    REQUIRE(occurrences(got.err, "(unresolved_asset)") == 1);
}
