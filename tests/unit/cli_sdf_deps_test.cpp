#include "cli_output_fixture.h"

#include "verbs/register_scanners.h"

#include "meios/bundle/scanner_registry.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <sstream>
#include <iterator>
#include <filesystem>
#include <system_error>

using namespace meios;

namespace
{

const std::string stl_body = "solid m\nendsolid m\n";

verb_run ran_deps(const std::string &document, const std::vector<std::string> &packages = {})
{
    cli::verb_context ctx;
    ctx.id            = "deps";
    ctx.positionals   = {document};
    ctx.package_paths = packages;
    return ran(ctx);
}

std::vector<std::string> file_names(const std::string &listed)
{
    std::vector<std::string> names;
    std::istringstream lines(listed);
    for(std::string line; std::getline(lines, line);)
        names.push_back(std::filesystem::path(line).filename().string());
    return names;
}

std::string sdf_model(const std::string &content)
{
    return "<sdf version=\"1.12\"><model name=\"m\">" + content + "</model></sdf>";
}

std::string sdf_shape(const std::string &kind, const std::string &uri)
{
    return "<" + kind + " name=\"" + kind + "\"><geometry><mesh><uri>" + uri + "</uri></mesh></geometry></" + kind + ">";
}

std::string sdf_link(const std::string &name, const std::string &uri)
{
    return "<link name=\"" + name + "\">" + sdf_shape("visual", uri) + "</link>";
}

std::string urdf_shape(const std::string &kind, const std::string &uri)
{
    return "<" + kind + "><geometry><mesh filename=\"" + uri + "\"/></geometry></" + kind + ">";
}

void require_failed(const verb_run &run, const std::string &code)
{
    CAPTURE(run.err);
    CHECK(run.code == 1);
    CHECK(run.out.empty());
    CHECK(occurrences(run.err, "[error]") == 1);
    CHECK(occurrences(run.err, "(" + code + ")") == 1);
}

void write_kit(const scratch_tree &tree)
{
    tree.write("kit/part.obj", "mtllib part.mtl\nv 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n");
    tree.write("kit/part.mtl", "newmtl skin\nmap_Kd skin.png\n");
    tree.write("kit/skin.png", "png");
    tree.write("kit/hull.stl", stl_body);
    tree.write("kit/arm.stl", stl_body);
}

bool obj_scanner_linked()
{
    scanner_registry registry;
    cli::register_scanners(registry);
    return registry.contains("obj");
}

}

TEST_CASE("cli_sdf: deps lists the meshes of a description that names its own package, if a root holds the package")
{
    const std::string document = sdf_fixture("bb8/model.sdf");
    const verb_run held        = ran_deps(document, {MEIOS_SDF_FIXTURE_DIR});
    CAPTURE(held.err);
    CHECK(held.code == 0);
    CHECK(file_names(held.out) == std::vector<std::string>{"shell.stl", "pendulum.stl"});

    const verb_run missed = ran_deps(document);
    require_failed(missed, "unresolved_asset");
    CHECK(missed.err.find("model://bb8/meshes/pendulum.stl") != std::string::npos);
}

TEST_CASE("cli_sdf: deps lists for an SDF model what it lists for the same robot in URDF, and writes nothing")
{
    const scratch_tree tree("meios_cli_sdf_deps_same");
    write_kit(tree);
    const std::string urdf = tree.write("robot.urdf",
                                        "<robot name=\"m\"><link name=\"a\">" + urdf_shape("visual", "model://kit/part.obj") + urdf_shape("collision", "model://kit/hull.stl") +
                                                "</link><link name=\"b\">" + urdf_shape("visual", "model://kit/arm.stl") + urdf_shape("collision", "model://kit/part.obj") +
                                                "</link><joint name=\"j\" type=\"fixed\"><parent link=\"a\"/><child link=\"b\"/></joint></robot>");
    const std::string sdf  = tree.write("model.sdf",
                                        sdf_model("<link name=\"a\">" + sdf_shape("collision", "model://kit/hull.stl") + sdf_shape("visual", "model://kit/part.obj") +
                                                  "</link><link name=\"b\">" + sdf_shape("visual", "model://kit/arm.stl") + sdf_shape("collision", "model://kit/part.obj") +
                                                  "</link><joint name=\"j\" type=\"fixed\"><parent>a</parent><child>b</child></joint>"));

    const verb_run listed = ran_deps(sdf, {tree.path("")});
    const verb_run wanted = ran_deps(urdf, {tree.path("")});
    CAPTURE(listed.err, wanted.err);
    CHECK(listed.code == 0);
    CHECK(wanted.code == 0);
    CHECK(listed.out == wanted.out);
    if(obj_scanner_linked())
        CHECK(file_names(listed.out) == std::vector<std::string>{"part.obj", "hull.stl", "arm.stl", "part.mtl", "skin.png"});
    CHECK(std::distance(std::filesystem::recursive_directory_iterator(tree.path("")), std::filesystem::recursive_directory_iterator()) == 8);
}

TEST_CASE("cli_sdf: deps lists the meshes of models that URDF cannot hold")
{
    const scratch_tree tree("meios_cli_sdf_deps_kinds");
    tree.write("a.stl", stl_body);
    tree.write("b.stl", stl_body);
    const std::string ends = "<parent>a</parent><child>b</child>";
    for(const std::string &joint :
        {"<joint name=\"j\" type=\"ball\">" + ends + "</joint>", "<joint name=\"j\" type=\"revolute\">" + ends + "<axis><xyz>0 0 1</xyz></axis></joint>", std::string()})
    {
        CAPTURE(joint);
        const verb_run run = ran_deps(tree.write("model.sdf", sdf_model(sdf_link("a", "a.stl") + sdf_link("b", "b.stl") + joint)));
        CAPTURE(run.err);
        CHECK(run.code == 0);
        CHECK(file_names(run.out) == std::vector<std::string>{"a.stl", "b.stl"});
    }
}

TEST_CASE("cli_sdf: deps warns of each setting that an SDF document has no use for, and refuses a malformed one")
{
    cli::verb_context ctx;
    ctx.id                           = "deps";
    ctx.positionals                  = {sdf_fixture("profile/mesh_beside_file.sdf")};
    ctx.arg_overrides                = {"a:=1"};
    ctx.value_flags["--eval"]        = "core";
    ctx.value_flags["--eval-policy"] = "warn";
    const verb_run warned            = ran(ctx);
    CAPTURE(warned.err);
    CHECK(warned.code == 0);
    CHECK(file_names(warned.out) == std::vector<std::string>{"shape.stl"});
    CHECK(occurrences(warned.err, "[warn]") == 3);
    CHECK(occurrences(warned.err, "argument override 'a:=1' binds nothing: an SDF document declares no arguments\n") == 1);
    CHECK(occurrences(warned.err, "--eval has no effect: an SDF document holds no expressions\n") == 1);
    CHECK(occurrences(warned.err, "--eval-policy has no effect: an SDF document holds no expressions\n") == 1);

    ctx.arg_overrides        = {"a"};
    const verb_run malformed = ran(ctx);
    CHECK(malformed.code == 1);
    CHECK(malformed.out.empty());
    CHECK(occurrences(malformed.err, "malformed argument override 'a'") == 1);
}

TEST_CASE("cli_sdf: deps says which library of a mesh is missing")
{
    if(!obj_scanner_linked())
        SKIP("the obj scanner is not linked into the command line");
    const scratch_tree tree("meios_cli_sdf_deps_library");
    tree.write("part.obj", "mtllib gone.mtl\nv 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n");
    const verb_run run = ran_deps(tree.write("model.sdf", sdf_model(sdf_link("a", "part.obj"))));
    CAPTURE(run.err);
    CHECK(run.code == 1);
    CHECK(run.out.empty());
    CHECK(run.err.find("gone.mtl") != std::string::npos);
    CHECK(occurrences(run.err, "[error] could not resolve 1 of the assets the model references\n") == 1);
}

TEST_CASE("cli_sdf: the name of a mesh forges no line of deps")
{
    const scratch_tree tree("meios_cli_sdf_deps_names");
    std::error_code absent;
    if(!std::filesystem::exists(tree.write("a\nb.stl", stl_body), absent))
        SKIP("the file system takes no line feed in a name");
    const verb_run run = ran_deps(tree.write("model.sdf", sdf_model(sdf_link("a", "a&#10;b.stl"))));
    CAPTURE(run.err);
    CHECK(run.code == 0);
    CHECK(file_names(run.out) == std::vector<std::string>{"a?b.stl"});
}

TEST_CASE("cli_sdf: deps names no file that is missing or lies outside every root")
{
    const scratch_tree tree("meios_cli_sdf_deps_missing");
    tree.write("in/here.stl", stl_body);
    tree.write("outside.stl", stl_body);
    require_failed(ran_deps(tree.write("in/gone.sdf", sdf_model(sdf_link("a", "here.stl") + sdf_link("b", "gone.stl")))), "unresolved_asset");
    require_failed(ran_deps(tree.write("in/out.sdf", sdf_model(sdf_link("a", "here.stl") + sdf_link("b", "../outside.stl")))), "uncontained_asset");
}
