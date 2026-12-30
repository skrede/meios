#include "cli_output_fixture.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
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

// Windows writes the separators of a path either way.
std::string without_fixture_directory(const std::string &text)
{
    std::filesystem::path directory(MEIOS_URDF_FIXTURE_DIR);
    const std::string generic = directory.generic_string();
    return replaced(replaced(text, generic, "<fixtures>"), directory.make_preferred().string(), "<fixtures>");
}

void require_golden(const verb_run &run, const std::string &name)
{
    CAPTURE(name, run.err);
    const std::string wanted = golden(name);
    REQUIRE_FALSE(wanted.empty());
    CHECK(run.code == 0);
    CHECK(without_fixture_directory(run.out) == wanted);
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
