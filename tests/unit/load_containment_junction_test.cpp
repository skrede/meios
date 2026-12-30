#include "xacro_include_tree.h"
#include "load_beside_root_fixture.h"
#include "xacro_include_optional_fixture.h"

#include <meios/urdf.h>

#include <meios/diagnostic/load_error.h>
#include <meios/diagnostic/diagnostic_code.h>

#include <catch2/catch_test_macros.hpp>

#if defined(_WIN32)

    #include <string>
    #include <vector>
    #include <cstdlib>
    #include <filesystem>

namespace
{

bool ran(const std::string &command)
{
    const std::string quiet = command + " >NUL 2>&1";
    return std::system(quiet.c_str()) == 0;
}

std::string quoted(const std::filesystem::path &path)
{
    return '"' + path.string() + '"';
}

bool junction(const std::filesystem::path &target, const std::filesystem::path &link)
{
    return ran("cmd /c mklink /J " + quoted(link) + " " + quoted(target));
}

bool refused_uncontained(const beside_root_fixture::load_outcome &loaded, const std::filesystem::path &document)
{
    if(loaded)
        return false;
    UNSCOPED_INFO(loaded.error().message);
    const meios::load_error &error = loaded.error();
    return error.code == meios::diagnostic_code::uncontained_asset && error.loc.line == 1 && error.loc.file.filename() == document.filename();
}

}

TEST_CASE("an include and a mesh through a junction beside their document out of every root refuse as uncontained", "[urdf][xacro][include][load][mesh][containment][link][junction]")
{
    const include_tree::tree held;
    held.write("outside/secret.xacro", include_tree::binds("secret"));
    held.write("outside/m.stl", "solid m\nendsolid m\n");
    std::filesystem::create_directories(held.root() / "doc");
    REQUIRE(junction(held.root() / "outside", held.root() / "doc" / "out"));
    std::vector<heard> records;

    const include_tree::expansion_result out = expand_top(held, include_tree::include("out/secret.xacro") + "<link name=\"${leaf}\"/>", records);
    REQUIRE_FALSE(include_tree::renders_link(out, "secret"));
    refuses(out, records, meios::diagnostic_code::uncontained_asset);
    const std::filesystem::path document = beside_root_fixture::mesh_document(held, "out/m.stl");
    CHECK(refused_uncontained(meios::load_urdf(document, beside_root_fixture::rooted(held)), document));
}

#endif
