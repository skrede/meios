#include "error_sink.h"
#include "xacro_include_tree.h"
#include "zip_source_fixture.h"

#include <meios/source_zip/zip_source.h>

#include <meios/io/source_stack.h>
#include <meios/io/source_handle.h>
#include <meios/io/source_lookup.h>
#include <meios/io/resolved_asset.h>

#include <meios/diagnostic/diagnostic_code.h>
#include <meios/diagnostic/operation_failure.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <utility>
#include <iterator>
#include <optional>
#include <filesystem>

using zip_source_fixture::arm;
using zip_source_fixture::opened;
using zip_source_fixture::opened_at;

namespace
{

const std::string mesh_bytes("solid\0link", 10);

std::filesystem::path scratch_root_of(const meios::resolved_asset &served)
{
    return served.source_root().value().parent_path();
}

std::ptrdiff_t entries_in(const std::filesystem::path &directory)
{
    return std::distance(std::filesystem::directory_iterator(directory), std::filesystem::directory_iterator());
}

meios::resolved_asset mesh_of(meios::zip_source &zip)
{
    const std::optional<meios::resolved_asset> found = zip.locate("arm", "meshes/link.stl");
    REQUIRE(found.has_value());
    return *found;
}

}

TEST_CASE("a served path outlives every move and dies with the stack", "[io][zip]")
{
    const include_tree::tree held;
    error_sink_test::error_sink heard;
    meios::zip_source zip             = opened(held, arm(), heard);
    const meios::resolved_asset mesh  = mesh_of(zip);
    const std::filesystem::path under = scratch_root_of(mesh);
    {
        meios::source_handle handle(std::move(zip));
        CHECK(include_tree::read_file(mesh.path()) == mesh_bytes);
        meios::source_stack stack;
        stack.push_back(std::move(handle));
        meios::source_stack moved = std::move(stack);
        CHECK(include_tree::read_file(mesh.path()) == mesh_bytes);
        const std::optional<meios::resolved_asset> again = moved.locate("arm", "meshes/link.stl", heard);
        REQUIRE(again.has_value());
        CHECK(again->path() == mesh.path());
    }
    CHECK_FALSE(std::filesystem::exists(mesh.path()));
    CHECK_FALSE(std::filesystem::exists(under));
}

TEST_CASE("a source assigned over removes its own tree and serves the other's", "[io][zip]")
{
    const include_tree::tree held;
    error_sink_test::error_sink heard;
    meios::zip_source first          = opened(held, arm(), heard);
    meios::zip_source second         = opened_at(held.root() / "robot.zip", heard);
    const meios::resolved_asset gone = mesh_of(first);
    const meios::resolved_asset kept = mesh_of(second);

    first = std::move(second);
    CHECK_FALSE(std::filesystem::exists(scratch_root_of(gone)));
    CHECK(mesh_of(first).path() == kept.path());
    CHECK(include_tree::read_file(kept.path()) == mesh_bytes);
}

TEST_CASE("nothing is unpacked before the first lookup into a package", "[io][zip]")
{
    const include_tree::tree held;
    error_sink_test::error_sink heard;
    std::vector<zip_source_fixture::entry> entries = arm();
    entries.push_back({"base/base.urdf", "base"});
    meios::source_stack stack{opened(held, entries, heard)};
    meios::source_handle &layer = stack.layers().front();

    const std::filesystem::path tree = statement_of(layer).directories.at(0);
    CHECK(layer.answers("arm", "meshes/link.stl"));
    CHECK(layer.packages().size() == 2);
    CHECK_FALSE(layer.locate("absent", "").has_value());
    CHECK(entries_in(tree) == 0);

    REQUIRE(layer.path_of("arm", "meshes/link.stl").has_value());
    CHECK(entries_in(tree) == 1);
    CHECK(std::filesystem::exists(tree / "arm" / "materials" / "textures" / "wood.png"));
}

TEST_CASE("a second lookup writes nothing and no staging directory is left", "[io][zip]")
{
    const include_tree::tree held;
    error_sink_test::error_sink heard;
    meios::zip_source zip            = opened(held, arm(), heard);
    const meios::resolved_asset mesh = mesh_of(zip);
    CHECK(entries_in(scratch_root_of(mesh)) == 1);

    const std::filesystem::path texture = mesh.source_root().value() / "arm" / "materials" / "textures" / "wood.png";
    REQUIRE(std::filesystem::remove(texture));
    CHECK(mesh_of(zip).path() == mesh.path());
    CHECK_FALSE(std::filesystem::exists(texture));
    CHECK(heard.errors.empty());
}

TEST_CASE("two sources over one archive hold separate trees", "[io][zip]")
{
    const include_tree::tree held;
    error_sink_test::error_sink heard;
    meios::zip_source kept                 = opened(held, arm(), heard);
    std::optional<meios::zip_source> other = opened_at(held.root() / "robot.zip", heard);
    const meios::resolved_asset mine       = mesh_of(kept);
    const meios::resolved_asset theirs     = mesh_of(*other);

    CHECK(mine.path() != theirs.path());
    other.reset();
    CHECK_FALSE(std::filesystem::exists(theirs.path()));
    CHECK(include_tree::read_file(mine.path()) == mesh_bytes);
}

TEST_CASE("a package that fails to unpack leaves nothing where it would be served", "[io][zip]")
{
    const include_tree::tree held;
    error_sink_test::error_sink heard;
    std::string bytes      = zip_source_fixture::archived(arm());
    const std::size_t data = bytes.find("wood", bytes.find("wood.png") + 8);
    REQUIRE(data != std::string::npos);
    bytes[data] = 'W';
    meios::source_stack stack{opened_at(held.write("robot.zip", bytes), heard)};
    meios::source_handle &layer = stack.layers().front();

    const std::filesystem::path tree         = statement_of(layer).directories.at(0);
    const meios::source_lookup_result failed = layer.try_locate("arm", "meshes/link.stl");
    REQUIRE_FALSE(failed.has_value());
    CHECK(failed.error().operation == meios::operation_kind::unpack);
    CHECK_FALSE(layer.try_locate("arm", "absent.stl").has_value());
    CHECK(entries_in(tree) == 0);
    CHECK(entries_in(tree.parent_path()) == 1);
    REQUIRE(heard.errors.size() == 1);
    CHECK(heard.errors.front().code == meios::diagnostic_code::unreadable_archive);
    CHECK(heard.errors.front().message.find("robot.zip!/arm/materials/textures/wood.png") != std::string::npos);
}
