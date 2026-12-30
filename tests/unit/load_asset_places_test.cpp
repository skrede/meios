#include "xacro_include_tree.h"
#include "load_asset_origin_fixture.h"
#include "load_asset_places_fixture.h"

#include <meios/urdf.h>

#include <meios/diagnostic/level.h>
#include <meios/diagnostic/completeness.h>
#include <meios/diagnostic/missing_asset.h>
#include <meios/diagnostic/diagnostic_code.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <fstream>
#include <filesystem>

using asset_places_fixture::only;
using asset_places_fixture::names;
using asset_places_fixture::attempt;
using asset_places_fixture::load_noted;
using asset_places_fixture::top_over_part;
using asset_places_fixture::warns_of_place;
using asset_origin_fixture::mesh_of;

namespace
{

attempt load_neither(const include_tree::tree &held, meios::missing_asset policy)
{
    meios::urdf_load_options opts;
    opts.on_missing = policy;
    return load_noted(top_over_part(held, "meshes/a.stl"), opts);
}

bool names_both_directories(const include_tree::tree &held, const attempt &made)
{
    return names(made.records.front(), held.root() / "parts") && names(made.records.front(), "'" + held.root().string() + "'");
}

}

TEST_CASE("an included mesh found only beside the top-level document loads with one warning naming both files", "[urdf][load][mesh][xacro]")
{
    const include_tree::tree held;
    const std::filesystem::path used     = held.write("meshes/a.stl", "top");
    const std::filesystem::path document = top_over_part(held, "meshes/a.stl");
    const attempt made                   = load_noted(document);

    REQUIRE(mesh_of(held, made.loaded, "a") == "meshes/a.stl");
    REQUIRE(warns_of_place(made));
    CHECK(names(made.records.front(), held.root() / "parts/part.xacro"));
    CHECK(names(made.records.front(), std::filesystem::canonical(used)));
    CHECK(made.records.front().loc.file == document);
    CHECK(made.records.front().loc.line > 0);
    CHECK(made.loaded->claims == meios::all_claims);
}

TEST_CASE("an included texture found only beside the top-level document warns as a mesh does", "[urdf][load][texture][xacro]")
{
    const include_tree::tree held;
    held.write("textures/t.png", "top");
    held.write("parts/part.xacro", include_tree::robot("<material name=\"m\"><texture filename=\"textures/t.png\"/></material><link name=\"a\"/>"));
    const attempt made = load_noted(held.write("top.xacro", include_tree::robot(include_tree::include("parts/part.xacro"))));

    CHECK(made.loaded.has_value());
    CHECK(warns_of_place(made));
}

TEST_CASE("an included mesh found beside both files takes the writing file's copy with one warning naming both copies", "[urdf][load][mesh][xacro]")
{
    const include_tree::tree held;
    const std::filesystem::path passed = held.write("meshes/a.stl", "top");
    const std::filesystem::path used   = held.write("parts/meshes/a.stl", "part");
    const attempt made                 = load_noted(top_over_part(held, "meshes/a.stl"));

    REQUIRE(mesh_of(held, made.loaded, "a") == "parts/meshes/a.stl");
    REQUIRE(warns_of_place(made));
    CHECK(names(made.records.front(), "using '" + std::filesystem::canonical(used).string() + "'"));
    CHECK(names(made.records.front(), std::filesystem::canonical(passed)));
    CHECK(made.loaded->claims == meios::all_claims);
}

TEST_CASE("an included mesh linked to the copy beside the top-level document is one file and gives no record", "[urdf][load][mesh][link]")
{
    const include_tree::tree held;
    const std::filesystem::path real = held.write("meshes/a.stl", "top");
    std::filesystem::create_directories(held.root() / "parts" / "meshes");
    if(!include_tree::linked(real, held.root() / "parts" / "meshes" / "a.stl"))
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }
    const attempt made = load_noted(top_over_part(held, "meshes/a.stl"));

    REQUIRE(mesh_of(held, made.loaded, "a") == "meshes/a.stl");
    CHECK(made.records.empty());
}

TEST_CASE("an included mesh found only beside the file that writes it gives no record", "[urdf][load][mesh][xacro]")
{
    const include_tree::tree held;
    held.write("parts/meshes/a.stl", "part");
    const attempt made = load_noted(top_over_part(held, "meshes/a.stl"));

    REQUIRE(mesh_of(held, made.loaded, "a") == "parts/meshes/a.stl");
    CHECK(made.records.empty());
}

TEST_CASE("an included mesh found nowhere refuses once and names both directories", "[urdf][load][mesh][xacro]")
{
    const include_tree::tree held;
    const attempt made = load_neither(held, meios::missing_asset::fail);

    CHECK_FALSE(made.loaded.has_value());
    REQUIRE(only(made, meios::level::error, meios::diagnostic_code::unresolved_asset));
    CHECK(names_both_directories(held, made));
}

TEST_CASE("an included mesh found nowhere is graded by the missing-asset policy", "[urdf][load][mesh][xacro]")
{
    const include_tree::tree held;
    const attempt warned = load_neither(held, meios::missing_asset::warn);
    REQUIRE(warned.loaded.has_value());
    REQUIRE(only(warned, meios::level::warn, meios::diagnostic_code::unresolved_asset));
    CHECK(names_both_directories(held, warned));

    const attempt skipped = load_neither(held, meios::missing_asset::skip);
    REQUIRE(skipped.loaded.has_value());
    CHECK(skipped.records.empty());
    CHECK_FALSE(meios::has(skipped.loaded->claims, meios::completeness::deployment_complete));
}

TEST_CASE("an included mesh the caller's relative root leads to nothing refuses naming that place too", "[urdf][load][mesh]")
{
    const include_tree::tree held;
    meios::urdf_load_options opts;
    opts.package_roots = {"no_such_root"};
    const attempt made = load_noted(top_over_part(held, "no_such_root/p/a.stl"), opts);

    REQUIRE(only(made, meios::level::error, meios::diagnostic_code::unresolved_asset));
    CHECK(names_both_directories(held, made));
    CHECK(names(made.records.front(), std::filesystem::current_path() / "no_such_root" / "p" / "a.stl"));
}

TEST_CASE("a percent sign in a relative mesh path of an included file is no escape", "[urdf][load][mesh]")
{
    const include_tree::tree held;
    held.write("parts/a b.stl", "decoded");
    held.write("parts/a%20b.stl", "as written");
    const attempt made = load_noted(top_over_part(held, "a%20b.stl"));

    CHECK(mesh_of(held, made.loaded, "a") == "parts/a%20b.stl");
    CHECK(made.records.empty());
}

TEST_CASE("a relative mesh name outside ASCII in an included file is found by its own bytes", "[urdf][load][mesh]")
{
    const include_tree::tree held;
    const std::filesystem::path name(u8"b\u00e5se.stl");
    std::filesystem::create_directories(held.root() / "parts");
    std::ofstream(held.root() / "parts" / name, std::ios::binary) << "part";
    const attempt made = load_noted(top_over_part(held, "b\xC3\xA5se.stl"));

#ifdef _WIN32
    // The narrow text is read in the code page there, so the name may be another file's.
    CHECK((made.loaded.has_value() || only(made, meios::level::error, meios::diagnostic_code::unresolved_asset)));
#else
    CHECK(mesh_of(held, made.loaded, "a") == "parts/b\xC3\xA5se.stl");
    CHECK(made.records.empty());
#endif
}
