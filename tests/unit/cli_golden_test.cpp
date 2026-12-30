#include "cli_output_fixture.h"

#include <catch2/catch_test_macros.hpp>

#include <tuple>
#include <string>
#include <vector>
#include <cstddef>
#include <filesystem>

namespace
{

std::string replaced(std::string text, const std::string &from, const std::string &to)
{
    for(std::size_t at = text.find(from); at != std::string::npos; at = text.find(from, at + to.size()))
        text.replace(at, from.size(), to);
    return text;
}

// Windows writes a path with backslashes, which JSON doubles; no golden here holds one of its own.
std::string with_slashes(const std::string &text)
{
    return replaced(replaced(text, "\\\\", "/"), "\\", "/");
}

std::string shown_from(const std::filesystem::path &directory, const std::string &mark, const std::string &text)
{
    return replaced(with_slashes(text), directory.generic_string(), mark);
}

void require_golden(const verb_run &run, const std::string &name, int code = 0)
{
    CAPTURE(name, run.err);
    const std::string wanted = golden(name);
    REQUIRE_FALSE(wanted.empty());
    CHECK(run.code == code);
    CHECK(shown_from(MEIOS_URDF_FIXTURE_DIR, "<fixtures>", run.out) == wanted);
}

verb_run ran_validate(const std::string &document, const std::string &format)
{
    meios::cli::verb_context ctx;
    ctx.id                      = "validate";
    ctx.positionals             = {document};
    ctx.value_flags["--format"] = format;
    return ran(ctx);
}

std::string meshes(const std::string &visual, const std::string &collision)
{
    return "<visual><geometry><mesh filename=\"meshes/" + visual + "\"/></geometry></visual><collision><geometry><mesh filename=\"meshes/" + collision + "\"/></geometry></collision>";
}

}

TEST_CASE("cli_golden: info prints a branched robot as recorded")
{
    require_golden(ran_info(fixture("branched_all_joints.urdf")), "cli_info/branched.txt");
    require_golden(ran_info(fixture("branched_all_joints.urdf"), "json"), "cli_info/branched.json");
}

TEST_CASE("cli_golden: info prints a mesh that is not found as recorded")
{
    require_golden(ran_info(fixture("package_mesh.urdf")), "cli_info/unresolved_mesh.txt");
    require_golden(ran_info(fixture("package_mesh.urdf"), "json"), "cli_info/unresolved_mesh.json");
}

TEST_CASE("cli_golden: tree draws several roots as recorded")
{
    require_golden(ran_tree(fixture("multi_root.urdf")), "cli_tree/multi_root.txt");
    require_golden(ran_tree(fixture("multi_root.urdf"), true), "cli_tree/multi_root.dot");
}

TEST_CASE("cli_golden: validate tells the classes of URDF and xacro as recorded")
{
    const std::vector<std::tuple<std::string, std::string, int>> runs = {
            {"ok", "branched_all_joints.urdf", 0}, {"malformed", "orphan_joint.urdf", 1}, {"connectivity", "multi_root.urdf", 2}, {"unsupported", "unsupported_xacro.xacro", 4}};
    for(const auto &[name, document, code] : runs)
    {
        require_golden(ran_validate(fixture(document), ""), "cli_validate/" + name + ".txt", code);
        require_golden(ran_validate(fixture(document), "json"), "cli_validate/" + name + ".json", code);
    }
}

TEST_CASE("cli_golden: deps lists the meshes of a URDF robot as recorded, one of two shapes once")
{
    const scratch_tree tree("meios_cli_golden_deps");
    for(const std::string name : {"a", "hull", "b"})
        tree.write("meshes/" + name + ".stl", "solid " + name + "\nendsolid " + name + "\n");
    meios::cli::verb_context ctx;
    ctx.id          = "deps";
    ctx.positionals = {tree.write("doc.urdf",
                                  "<robot name=\"r\"><link name=\"a\">" + meshes("a.stl", "hull.stl") + "</link><link name=\"b\">" + meshes("b.stl", "a.stl") +
                                          "</link><joint name=\"j\" type=\"fixed\"><parent link=\"a\"/><child link=\"b\"/></joint></robot>")};

    const verb_run run = ran(ctx);
    CAPTURE(run.err);
    CHECK(run.code == 0);
    CHECK(shown_from(std::filesystem::canonical(tree.path("")), "<tree>", run.out) == golden("cli_deps/meshes.txt"));
}
