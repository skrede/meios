#include "cli_output_fixture.h"

#include "complete.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <sstream>
#include <filesystem>

using namespace meios;

namespace
{

std::vector<std::string> mesh_lines(const std::string &document, const std::string &packages)
{
    cli::verb_context ctx;
    ctx.id             = "info";
    ctx.positionals    = {document};
    ctx.package_paths  = {packages};
    const verb_run run = ran(ctx);
    CAPTURE(run.err);
    CHECK(run.code == 0);

    std::vector<std::string> found;
    std::istringstream printed(run.out);
    for(std::string line; std::getline(printed, line);)
        if(line.starts_with("mesh: "))
            found.push_back(line);
    return found;
}

std::string urdf_visual(const std::string &reference)
{
    return "<visual><geometry><mesh filename=\"" + reference + "\"/></geometry></visual>";
}

std::string sdf_visual(const std::string &name, const std::string &reference)
{
    return "<visual name=\"" + name + "\"><geometry><mesh><uri>" + reference + "</uri></mesh></geometry></visual>";
}

std::string completed_roots(const std::string &document)
{
    cout_capture out;
    cerr_capture err;
    cli::run_complete({"tree", document, "--root", "--", ""});
    CHECK(err.str().empty());
    return out.str();
}

}

TEST_CASE("cli_sdf: info says which roots float and where they start")
{
    const verb_run text = ran_info(sdf_fixture("cli/floating_roots.sdf"));
    CHECK(text.code == 0);
    CHECK(text.err.find("[warn]") == std::string::npos);
    CHECK(text.out == golden("cli_info/floating_roots.txt"));

    const verb_run json = ran_info(sdf_fixture("cli/floating_roots.sdf"), "json");
    CHECK(json.code == 0);
    CHECK(json.out == golden("cli_info/floating_roots.json"));
}

TEST_CASE("cli_sdf: info of a model that the world holds has an empty array and no line")
{
    const std::string held = sdf_fixture("profile/joint_parent_world_two_trees.sdf");
    CHECK(ran_info(held).out.find("floating_root") == std::string::npos);
    CHECK(ran_info(held, "json").out.ends_with(",\"meshes\":[],\"floating_roots\":[],\"loops\":[]}\n"));
}

TEST_CASE("cli_sdf: info names the meshes of an SDF model as it does those of a URDF robot")
{
    const scratch_tree tree("meios_cli_sdf_mesh");
    tree.write("beside/near.stl", "solid near\nendsolid near\n");
    tree.write("arm/far.stl", "solid far\nendsolid far\n");
    const std::string urdf = tree.write("robot.urdf",
                                        "<robot name=\"m\"><link name=\"base\">" + urdf_visual("beside/near.stl") + urdf_visual("model://arm/far.stl") +
                                                urdf_visual("model://arm/none.stl") + "</link></robot>");
    const std::string sdf  = tree.write("model.sdf",
                                        "<sdf version=\"1.12\"><model name=\"m\"><link name=\"base\">" + sdf_visual("a", "beside/near.stl") + sdf_visual("b", "model://arm/far.stl") +
                                                sdf_visual("c", "model://arm/none.stl") + "</link></model></sdf>");

    const std::vector<std::string> printed = mesh_lines(sdf, tree.path(""));
    CHECK(printed == mesh_lines(urdf, tree.path("")));
    REQUIRE(printed.size() == 3);
    CHECK(printed[0].starts_with("mesh: beside/near.stl -> "));
    CHECK(printed[1].starts_with("mesh: model://arm/far.stl -> "));
    CHECK(printed[2] == "mesh: model://arm/none.stl");
}

TEST_CASE("cli_sdf: no name of an SDF document forges a line or a member of info")
{
    const scratch_tree tree("meios_cli_sdf_names");
    const std::string forged = "&quot;&#10;floating_root: x";
    const std::string document =
            tree.write("model.sdf", "<sdf version=\"1.12\"><model name=\"m" + forged + "\"><link name=\"b" + forged + "\">" + sdf_visual("v", "a" + forged) + "</link></model></sdf>");

    const std::string text = ran_info(document).out;
    CHECK(text.starts_with("name: m\"?floating_root: x\n"));
    CHECK(text.find("\nmesh: a\"?floating_root: x\n") != std::string::npos);
    CHECK(text.find("\nfloating_root: b\"?floating_root: x at 0.0 0.0 0.0 rpy 0.0 0.0 0.0\n") != std::string::npos);
    CHECK(occurrences(text, "\nfloating_root: ") == 1);

    const std::string json = ran_info(document, "json").out;
    CHECK(json.find("\"floating_roots\":[{\"link\":\"b\\\"\\u000afloating_root: x\",\"initial\":") != std::string::npos);
    CHECK(occurrences(json, "\n") == 1);
}

TEST_CASE("cli_sdf: tree --root completes the links of an SDF model, and nothing for one that does not load")
{
    CHECK(completed_roots(sdf_fixture("cli/floating_roots.sdf")) == "base\narm\nhand\ncart\npedestal\nlamp\nworld\n:4\n");
    CHECK(completed_roots(sdf_fixture("profile/mesh_not_found.sdf")) == "base\n:4\n");
    CHECK(completed_roots(sdf_fixture("profile/joint_loop.sdf")) == "base\narm\nhand\n:4\n");
    CHECK(completed_roots(sdf_fixture("profile/joint_second_parent.sdf")) == ":4\n");
}
