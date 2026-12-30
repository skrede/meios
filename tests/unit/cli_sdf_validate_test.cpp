#include "cli_output_fixture.h"

#include "verbs/validate.h"
#include "verbs/validate_sdf.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <utility>
#include <filesystem>
#include <system_error>

using namespace meios;

namespace
{

verb_run ran_validate(const std::string &document, const std::string &format = "", const std::vector<std::string> &packages = {})
{
    cli::verb_context ctx;
    ctx.id                      = "validate";
    ctx.positionals             = {document};
    ctx.package_paths           = packages;
    ctx.value_flags["--format"] = format;
    return ran(ctx);
}

void require_sound(const std::string &document, const std::vector<std::string> &packages = {})
{
    CAPTURE(document);
    const verb_run text = ran_validate(document, "", packages);
    CHECK(text.code == 0);
    CHECK(text.out == "validation: OK (exit 0)\n");
    CHECK(ran_validate(document, "json", packages).out == "{\"status\":\"ok\",\"exit_code\":0,\"classes\":[]}\n");
}

// The class and the one message in it, for a document with one error.
void require_one(const std::string &document, int code, const std::string &klass, const std::string &message)
{
    CAPTURE(document);
    const verb_run run = ran_validate(document);
    CAPTURE(run.out);
    const std::string number = std::to_string(code);
    CHECK(run.code == code);
    CHECK(run.out.starts_with("validation: FAIL (exit " + number + ")\n[" + number + "] " + klass + ":\n  - "));
    CHECK(occurrences(run.out, "\n") == 3);
    CHECK(occurrences(run.out, message) == 1);
}

std::string sdf_mesh(const std::string &uri)
{
    return "<visual name=\"v\"><geometry><mesh><uri>" + uri + "</uri></mesh></geometry></visual>";
}

std::string sdf_model(const std::string &content, const std::string &declared = "")
{
    return "<sdf version=\"1.12\"" + declared + "><model name=\"m\">" + content + "</model></sdf>";
}

const std::string second_parent = "<link name=\"c\"/><joint name=\"j\" type=\"fixed\"><parent>a</parent><child>b</child></joint>"
                                  "<joint name=\"k\" type=\"fixed\"><parent>c</parent><child>b</child></joint>";

}

TEST_CASE("cli_sdf: validate finds a sound SDF model sound, with several floating roots or a mesh that is not found")
{
    require_sound(sdf_fixture("cli/floating_roots.sdf"));
    require_sound(sdf_fixture("bb8/model.sdf"), {MEIOS_SDF_FIXTURE_DIR});
    require_sound(sdf_fixture("bb8/model.sdf"));
    require_sound(sdf_fixture("profile/mesh_not_found.sdf"));
}

TEST_CASE("cli_sdf: validate finds a model with loops sound")
{
    require_sound(sdf_fixture("four_bar/four_bar.sdf"));
    require_sound(sdf_fixture("profile/joint_loop.sdf"));
    require_sound(sdf_fixture("profile/joint_parent_world_twice.sdf"));
}

TEST_CASE("cli_sdf: validate tells a second parent as a fault of connectivity")
{
    require_one(sdf_fixture("profile/joint_second_parent.sdf"), 2, "connectivity", "holds already");
}

TEST_CASE("cli_sdf: validate tells every other error of the reader as malformed")
{
    const std::vector<std::pair<std::string, std::string>> refused = {{"joint_end_unknown", "no frame of the model is named 'hand'"},
                                                                      {"plugin_in_model", "is refused: it names code to load"},
                                                                      {"version_missing", "declares no version"},
                                                                      {"joint_limit_not_a_number", "joint_limit_not_a_number.sdf:"},
                                                                      {"pose_three_numbers", "needs 6 numbers but has 3"},
                                                                      {"joint_on_one_link", "joint_on_one_link.sdf:"},
                                                                      {"text_after_root", "trailing content"},
                                                                      {"xml_unclosed", "Start-end tags mismatch"}};
    for(const auto &[name, message] : refused)
        require_one(sdf_fixture("profile/" + name + ".sdf"), 1, "malformed", message);
}

TEST_CASE("cli_sdf: validate shows the errors of both classes and answers with the lower one")
{
    const scratch_tree tree("meios_cli_sdf_validate_both");
    const std::string document = tree.write("model.sdf", sdf_model("<link name=\"a\">" + sdf_mesh("http://host/a.stl") + "</link><link name=\"b\"/>" + second_parent));
    const verb_run text        = ran_validate(document);
    CAPTURE(text.out);
    CHECK(text.code == 1);
    CHECK(text.out.starts_with("validation: FAIL (exit 1)\n[1] malformed:\n  - "));
    CHECK(occurrences(text.out, "unsupported URI scheme") == 1);
    CHECK(occurrences(text.out, "\n[2] connectivity:\n  - ") == 1);
    CHECK(occurrences(text.out, "holds already") == 1);
    CHECK(occurrences(text.out, "\n") == 5);

    const verb_run json = ran_validate(document, "json");
    CHECK(json.code == 1);
    CHECK(json.out.starts_with("{\"status\":\"fail\",\"exit_code\":1,\"classes\":[{\"code\":1,\"class\":\"malformed\",\"messages\":[\""));
    CHECK(occurrences(json.out, "{\"code\":2,\"class\":\"connectivity\",\"messages\":[\"") == 1);
}

TEST_CASE("cli_sdf: validate tells a mesh that leaves its package as malformed")
{
    const scratch_tree tree("meios_cli_sdf_validate_out");
    tree.write("outside.stl", "solid m\nendsolid m\n");
    require_one(tree.write("in/model.sdf", sdf_model("<link name=\"a\">" + sdf_mesh("../outside.stl") + "</link>")), 1, "malformed", "../outside.stl");
}

TEST_CASE("cli_sdf: an SDF document that declares the namespace of xacro is not expanded")
{
    const scratch_tree tree("meios_cli_sdf_validate_xacro");
    const std::string declared = " xmlns:xacro=\"http://www.ros.org/wiki/xacro\"";
    require_sound(tree.write("sound.sdf", sdf_model("<link name=\"${lambda: 1}\"/>", declared)));
    require_one(tree.write("held_twice.sdf", sdf_model("<link name=\"a\"/><link name=\"b\"/>" + second_parent, declared)), 2, "connectivity", "holds already");
}

TEST_CASE("cli_sdf: no name of an SDF document forges a line of the report")
{
    const scratch_tree tree("meios_cli_sdf_validate_names");
    require_one(tree.write("model.sdf", sdf_model("<link name=\"a\"/><joint name=\"j&#10;[2] x\" type=\"fixed\"><parent>a</parent><child>none</child></joint>")), 1, "malformed",
                "j\\n[2] x");
}

TEST_CASE("cli_sdf: resolve measures a reference from an SDF document, and args finds none to list")
{
    const scratch_tree tree("meios_cli_sdf_resolve");
    const std::string mesh     = tree.write("meshes/a.stl", "solid m\nendsolid m\n");
    const std::string document = tree.write("doc.sdf", sdf_model("<link name=\"a\"/>"));
    cli::verb_context ctx;
    ctx.id                  = "resolve";
    ctx.positionals         = {document, "meshes/a.stl"};
    const verb_run resolved = ran(ctx);
    CHECK(resolved.code == 0);
    CHECK(resolved.out == std::filesystem::canonical(mesh).string() + "\n");

    ctx.id                = "args";
    ctx.positionals       = {document};
    const verb_run listed = ran(ctx);
    CHECK(listed.code == 0);
    CHECK(listed.out.empty());
}

TEST_CASE("cli_sdf: a file that is gone when it is loaded is malformed and not sound")
{
    const cli::validation_report report = cli::classify_sdf(sdf_fixture("this_file_does_not_exist.sdf"), {});
    CHECK(cli::exit_code(report) == 1);
}
