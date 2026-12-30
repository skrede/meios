#include "xacro_include_tree.h"
#include "load_asset_origin_fixture.h"
#include "load_asset_places_fixture.h"

#include <meios/urdf.h>

#include <meios/diagnostic/level.h>
#include <meios/diagnostic/completeness.h>
#include <meios/diagnostic/diagnostic_code.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <filesystem>
#include <string_view>

using asset_places_fixture::only;
using asset_places_fixture::names;
using asset_places_fixture::attempt;
using asset_places_fixture::load_noted;
using asset_places_fixture::part_writing;
using asset_places_fixture::top_over_part;
using asset_places_fixture::warns_of_place;
using asset_origin_fixture::mesh_of;

namespace
{

const std::string own_mesh = "parts/meshes/a.stl";
const std::string top_mesh = "meshes/a.stl";

bool link_at(const include_tree::tree &held, const std::string &relative, const std::filesystem::path &target)
{
    const std::filesystem::path link = held.root() / relative;
    std::filesystem::create_directories(link.parent_path());
    if(include_tree::linked(target, link))
        return true;
    SUCCEED("this host cannot create a symlink");
    return false;
}

bool loops_at(const include_tree::tree &held, const std::string &relative)
{
    return link_at(held, relative, held.root() / relative);
}

attempt load_part(const include_tree::tree &held, std::string_view filename = "meshes/a.stl")
{
    return load_noted(top_over_part(held, filename));
}

attempt load_packaged(const include_tree::tree &packages, std::string_view filename)
{
    const include_tree::tree held;
    packages.write("pkgs/p/urdf/part.xacro", part_writing(filename));
    meios::urdf_load_options opts;
    opts.package_roots = {packages.root() / "pkgs"};
    return load_noted(held.write("top.xacro", include_tree::robot(include_tree::include("package://p/urdf/part.xacro"))), opts);
}

bool refused_with_cause(const attempt &made)
{
    return !made.loaded.has_value() && only(made, meios::level::error, meios::diagnostic_code::unresolved_asset) && made.records.front().cause &&
            made.records.front().cause->native.value() != 0;
}

}

TEST_CASE("an included mesh linked out of every admitted directory refuses although the top-level copy is valid", "[urdf][load][mesh][containment][link]")
{
    const include_tree::tree held;
    const include_tree::tree outside;
    held.write(top_mesh, "top");
    if(!link_at(held, own_mesh, outside.write("a.stl", "outside")))
        return;
    const attempt made = load_part(held);

    CHECK_FALSE(made.loaded.has_value());
    REQUIRE(only(made, meios::level::error, meios::diagnostic_code::uncontained_asset));
    CHECK(names(made.records.front(), held.root() / "parts/part.xacro"));
}

TEST_CASE("a mesh is read beside a file included through a directory outside every root, and a link into that directory refuses", "[urdf][load][mesh][containment][link]")
{
    const include_tree::tree held;
    const include_tree::tree outside;
    outside.write("secret.stl", "outside");
    std::filesystem::create_directories(outside.root() / "empty");
    const std::filesystem::path part = held.write("real/part.xacro", part_writing("secret.stl"));
    for(const std::string at : {"part.xacro", "empty/part.xacro"})
        if(!link_at(outside, at, part))
            return;
    const auto load_through = [&](const std::string &at)
    { return load_noted(held.write("top.xacro", include_tree::robot(include_tree::include((outside.root() / at).generic_string())))); };

    const attempt beside = load_through("part.xacro");
    CHECK(mesh_of(outside, beside.loaded, "a") == "secret.stl");
    CHECK(warns_of_place(beside));

    REQUIRE(link_at(held, "secret.stl", outside.root() / "secret.stl"));
    const attempt linked = load_through("empty/part.xacro");
    CHECK_FALSE(linked.loaded.has_value());
    CHECK(only(linked, meios::level::error, meios::diagnostic_code::uncontained_asset));
}

TEST_CASE("a mesh climbing out of its file's directory resolves inside the package and refuses above every root", "[urdf][load][mesh][containment][source]")
{
    const include_tree::tree packages;
    packages.write("pkgs/p/meshes/a.stl", "package");
    packages.write("secret.stl", "above");

    const attempt inside = load_packaged(packages, "../meshes/a.stl");
    CHECK(mesh_of(packages, inside.loaded, "a") == "pkgs/p/meshes/a.stl");
    CHECK(inside.records.empty());

    const attempt above = load_packaged(packages, "../../../secret.stl");
    CHECK_FALSE(above.loaded.has_value());
    CHECK(only(above, meios::level::error, meios::diagnostic_code::uncontained_asset));
}

TEST_CASE("an included mesh that fails beside its file warns with the cause and takes the top-level copy", "[urdf][load][mesh][link]")
{
    const include_tree::tree held;
    held.write(top_mesh, "top");
    if(!loops_at(held, own_mesh))
        return;
    const attempt made = load_part(held);

    REQUIRE(mesh_of(held, made.loaded, "a") == top_mesh);
    REQUIRE(made.records.size() == 2);
    CHECK(made.records[0].level == meios::level::warn);
    CHECK(made.records[0].code == meios::diagnostic_code::unresolved_asset);
    REQUIRE(made.records[0].cause.has_value());
    CHECK(made.records[0].cause->native.value() != 0);
    CHECK(made.records[1].level == meios::level::warn);
    CHECK(made.records[1].code == meios::diagnostic_code::ambiguous_asset_base);
    CHECK(made.loaded->claims == (meios::completeness::parsed | meios::completeness::topology_valid));
}

TEST_CASE("an included mesh that fails beside its file and answers nowhere else refuses with that cause", "[urdf][load][mesh][link]")
{
    const include_tree::tree held;
    const include_tree::tree outside;
    if(!loops_at(held, own_mesh))
        return;
    CHECK(refused_with_cause(load_part(held)));

    if(link_at(held, top_mesh, outside.write("a.stl", "outside")))
        CHECK(refused_with_cause(load_part(held)));
}

TEST_CASE("an included mesh missing beside its file refuses as the top-level place does", "[urdf][load][mesh][containment][link]")
{
    const include_tree::tree held;
    const include_tree::tree outside;
    if(!loops_at(held, top_mesh))
        return;
    CHECK(refused_with_cause(load_part(held)));

    std::filesystem::remove(held.root() / top_mesh);
    if(!link_at(held, top_mesh, outside.write("a.stl", "outside")))
        return;
    const attempt escaped = load_part(held);
    CHECK_FALSE(escaped.loaded.has_value());
    CHECK(only(escaped, meios::level::error, meios::diagnostic_code::uncontained_asset));
}

TEST_CASE("an included mesh found beside its file says nothing of a top-level copy that cannot be used", "[urdf][load][mesh][link]")
{
    const include_tree::tree held;
    held.write(own_mesh, "part");
    if(!loops_at(held, top_mesh))
        return;
    const attempt made = load_part(held);

    CHECK(mesh_of(held, made.loaded, "a") == own_mesh);
    CHECK(made.records.empty());
}

TEST_CASE("a directory of the mesh's name beside the included file is no hit, and the fallback warns", "[urdf][load][mesh]")
{
    const include_tree::tree held;
    held.write(top_mesh, "top");
    held.write(own_mesh + "/inside", "a directory");
    const attempt made = load_part(held);

    CHECK(mesh_of(held, made.loaded, "a") == top_mesh);
    CHECK(warns_of_place(made));
}

TEST_CASE("an empty filename in an included file refuses once as malformed", "[urdf][load][mesh]")
{
    const include_tree::tree held;
    const attempt made = load_part(held, "");

    CHECK_FALSE(made.loaded.has_value());
    CHECK(only(made, meios::level::error, meios::diagnostic_code::malformed_asset_uri));
}
