#include "xacro_include_tree.h"
#include "bundle_reload_fixture.h"

#include <meios/bundle.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <filesystem>
#include <string_view>

using bundle_reload::meshes;
using bundle_reload::mesh_bytes;
using bundle_reload::round_trip;
using bundle_reload::bundle_and_load;
using bundle_reload::mesh_references;

namespace
{

constexpr std::string_view hash_digits = "0123456789abcdef";

// The directory of a reference from outside the bundle's own tree is the bundle's name and eight digits of a hash.
bool names_a_copy_of_its_own(const std::string &reference, std::string_view kind, std::string_view file)
{
    const std::string head = "package://bun/" + std::string(kind) + "/bun-";
    const std::size_t hash = 8;
    const std::string tail = '/' + std::string(file);
    if(!reference.starts_with(head) || reference.size() != head.size() + hash + tail.size() || !reference.ends_with(tail))
        return false;
    return reference.substr(head.size(), hash).find_first_not_of(hash_digits) == std::string::npos;
}

std::string file_uri(const std::filesystem::path &file)
{
    std::string text = file.generic_string();
    if(!text.starts_with('/'))
        text.insert(0, 1, '/');
    for(std::size_t at = text.find(' '); at != std::string::npos; at = text.find(' ', at))
        text.replace(at, 1, "%20");
    return "file://" + text;
}

}

TEST_CASE("a mesh reference climbing out of the document's directory is bundled so that it loads again", "[bundle][layout]")
{
    const include_tree::tree held;
    held.write("root/meshes/a.stl", "climbed");

    const round_trip trip = bundle_and_load(held, meshes({"../meshes/a.stl"}));

    CHECK(trip.out.status == meios::emit_status::ok);
    CHECK(trip.manifest.entries.size() == 1);
    REQUIRE(trip.reloaded.has_value());
    CHECK(names_a_copy_of_its_own(mesh_references(trip.reloaded).front(), "meshes", "a.stl"));
    CHECK(mesh_bytes(trip.reloaded) == std::vector<std::string>{"climbed"});
}

TEST_CASE("an absolute mesh path and a file URI are bundled so that they load again", "[bundle][layout]")
{
    const include_tree::tree held;
    const std::filesystem::path plain  = held.write("root/meshes/plain.stl", "absolute");
    const std::filesystem::path spaced = held.write("root/meshes/two words.stl", "encoded");

    const round_trip trip = bundle_and_load(held, meshes({plain.generic_string(), file_uri(spaced)}));

    CHECK(trip.out.status == meios::emit_status::ok);
    CHECK(trip.manifest.entries.size() == 2);
    REQUIRE(trip.reloaded.has_value());
    CHECK(names_a_copy_of_its_own(mesh_references(trip.reloaded).front(), "meshes", "plain.stl"));
    CHECK(names_a_copy_of_its_own(mesh_references(trip.reloaded).back(), "meshes", "two words.stl"));
    CHECK(mesh_bytes(trip.reloaded) == std::vector<std::string>{"absolute", "encoded"});
}

TEST_CASE("climbing references with one file name in two directories each keep their own bytes", "[bundle][layout]")
{
    const include_tree::tree held;
    held.write("root/one/m.stl", "first");
    held.write("root/two/m.stl", "second");

    const round_trip trip = bundle_and_load(held, meshes({"../one/m.stl", "../two/m.stl"}));

    CHECK(trip.out.status == meios::emit_status::ok);
    CHECK(trip.manifest.entries.size() == 2);
    REQUIRE(trip.reloaded.has_value());
    CHECK(mesh_bytes(trip.reloaded) == std::vector<std::string>{"first", "second"});
}

TEST_CASE("links into one content store keep the names they are referenced by and their own bytes", "[bundle][layout]")
{
    const include_tree::tree held;
    const std::filesystem::path first  = held.write("root/store/first", "first");
    const std::filesystem::path second = held.write("root/store/second", "second");
    std::filesystem::create_directories(held.root() / "root/one");
    std::filesystem::create_directories(held.root() / "root/two");
    if(!include_tree::linked(first, held.root() / "root/one/m.stl") || !include_tree::linked(second, held.root() / "root/two/m.stl"))
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }

    const round_trip trip = bundle_and_load(held, meshes({"../one/m.stl", "../two/m.stl"}));

    CHECK(trip.out.status == meios::emit_status::ok);
    REQUIRE(trip.reloaded.has_value());
    for(const std::string &reference : mesh_references(trip.reloaded))
        CHECK(names_a_copy_of_its_own(reference, "meshes", "m.stl"));
    CHECK(mesh_bytes(trip.reloaded) == std::vector<std::string>{"first", "second"});
}

TEST_CASE("a climbing texture reference is bundled among the textures and loads again", "[bundle][layout][texture]")
{
    const include_tree::tree held;
    held.write("root/textures/wood.png", "grain");

    const round_trip trip = bundle_and_load(held, include_tree::robot("<material name=\"wood\"><texture filename=\"../textures/wood.png\"/></material><link name=\"base\"/>"));

    CHECK(trip.out.status == meios::emit_status::ok);
    REQUIRE(trip.reloaded.has_value());
    REQUIRE(trip.reloaded->robot.materials.size() == 1);
    const meios::material<> &wood = trip.reloaded->robot.materials.front();
    REQUIRE(wood.texture.has_value());
    CHECK(names_a_copy_of_its_own(*wood.texture, "textures", "wood.png"));
    REQUIRE(wood.resolved_texture.has_value());
    CHECK(include_tree::read_file(*wood.resolved_texture) == "grain");
}
