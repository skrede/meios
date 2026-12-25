#include "xacro_include_tree.h"
#include "flatten_rebased_fixture.h"
#include "load_asset_places_fixture.h"
#include "load_served_document_fixture.h"

#include <meios/urdf.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <fstream>
#include <filesystem>
#include <string_view>
#include <system_error>

using asset_places_fixture::warns_of_place;
using served_document_fixture::writing;
using flatten_rebased_fixture::texts;
using flatten_rebased_fixture::reloads_as;
using flatten_rebased_fixture::round_trip;
using flatten_rebased_fixture::flatten_and_load;

namespace
{

// Greek, Hebrew, Thai and Japanese: letters no single-script code page holds together.
const std::filesystem::path unspelled(u8"\u03B1\u05D0\u0E01\u65E5");

bool code_page_spells(const std::filesystem::path &path)
try
{
    return !path.string().empty();
}
catch(const std::system_error &)
{
    return false;
}

void put(const std::filesystem::path &file, std::string_view text)
{
    std::filesystem::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary) << text;
}

// A package root whose name no code page can spell, holding a package whose part.xacro names the mesh beside it.
meios::load_options over_unspelled_root(const include_tree::tree &held)
{
    const std::filesystem::path root = held.root() / unspelled;
    put(root / "q/part.xacro", writing("a.stl"));
    put(root / "q/a.stl", "mesh");
    std::filesystem::create_directories(root / "q/sub");
    meios::load_options opts;
    opts.package_roots = {root};
    return opts;
}

std::filesystem::path top_including(const include_tree::tree &held, std::string_view included)
{
    return held.write("T/top.xacro", include_tree::robot(include_tree::include(included)));
}

}

TEST_CASE("a mesh under a directory no code page can spell is flattened to its package reference", "[urdf][flatten][mesh][encoding]")
{
    const include_tree::tree held;
    const meios::load_options opts = over_unspelled_root(held);
    const round_trip trip          = flatten_and_load(top_including(held, "package://q/part.xacro"), opts);

    CHECK(trip.first.records.empty());
    reloads_as(trip, {"package://q/a.stl"});
}

// The `..` leaves the include without a package to name, so only the directory's own spelling leads to the mesh.
TEST_CASE("a mesh only a directory no code page can spell leads to is flattened to a text that reaches it, or with a warning", "[urdf][flatten][mesh][encoding]")
{
    const include_tree::tree held;
    const meios::load_options opts = over_unspelled_root(held);
    const round_trip trip          = flatten_and_load(top_including(held, "package://q/sub/../part.xacro"), opts);

    if(code_page_spells(unspelled))
    {
        CHECK(trip.first.records.empty());
        reloads_as(trip, {(std::filesystem::path("..") / unspelled / "q/a.stl").generic_string()});
        return;
    }
    REQUIRE(warns_of_place(trip.first));
    CHECK(texts(trip.first) == std::vector<std::string>{"a.stl"});
    CHECK_FALSE(trip.again.loaded);
}
