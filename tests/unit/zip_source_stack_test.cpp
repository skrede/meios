#include "error_sink.h"
#include "xacro_include_tree.h"
#include "zip_source_fixture.h"
#include "load_asset_origin_fixture.h"
#include "load_asset_places_fixture.h"
#include "load_served_document_fixture.h"

#include <meios/source_zip/zip_errc.h>
#include <meios/source_zip/zip_source.h>

#include <meios/io/source_lookup.h>
#include <meios/io/served_reference.h>

#include <meios/diagnostic/diagnostic_code.h>
#include <meios/diagnostic/operation_failure.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <filesystem>
#include <string_view>

using zip_source_fixture::arm;
using zip_source_fixture::blames;
using zip_source_fixture::archived;
using zip_source_fixture::opened_at;
using asset_places_fixture::noted;
using asset_places_fixture::attempt;
using asset_places_fixture::part_writing;
using served_document_fixture::layered;
using served_document_fixture::written;
using served_document_fixture::mesh_bytes;

namespace
{

const meios::served_reference document{"arm", "urdf/arm.urdf"};

std::vector<std::filesystem::path> refused_archives(const include_tree::tree &held)
{
    const std::string whole = archived(arm());
    return {held.write("text.zip", "not an archive"), held.write("cut.zip", whole.substr(0, whole.size() / 2)), held.root() / "missing.zip"};
}

// Both packages complete, so a lookup that went on would load.
std::filesystem::path copies(const include_tree::tree &held, const std::string &root)
{
    return written(held, root, {{"arm", "urdf/arm.urdf", part_writing("package://arm/meshes/link.stl")}, {"arm", "meshes/link.stl", root}, {"base", "meshes/link.stl", root}});
}

std::vector<std::filesystem::path> documents(const include_tree::tree &held)
{
    return {held.write("package.urdf", part_writing("package://arm/meshes/link.stl")), held.write("find.xacro", part_writing("$(find arm)/meshes/link.stl")),
            held.write("include.xacro", include_tree::robot(include_tree::include("package://arm/urdf/arm.urdf"))),
            held.write("other.urdf", part_writing("package://base/meshes/link.stl"))};
}

void refuses_as_refused_archive(const include_tree::tree &held, const attempt &made)
{
    for(const noted &record : made.records)
    {
        UNSCOPED_INFO(meios::to_string(record.code) << ": " << record.message);
        CHECK_FALSE(asset_places_fixture::names(record, held.root() / "low"));
    }
    REQUIRE_FALSE(made.loaded.has_value());
    CHECK(blames(made, meios::zip_errc::refused_archive));
}

}

TEST_CASE("a refused archive refuses every load above a directory layer that holds the package complete", "[io][zip][source]")
{
    const include_tree::tree held;
    const std::filesystem::path low = copies(held, "low");
    for(const std::filesystem::path &archive : refused_archives(held))
    {
        CAPTURE(archive);
        layered stack;
        stack.source(opened_at(archive, stack.log())).directory(low);
        for(const std::filesystem::path &each : documents(held))
        {
            CAPTURE(each);
            refuses_as_refused_archive(held, stack.load(each));
        }
        refuses_as_refused_archive(held, stack.load(document));
    }
}

TEST_CASE("a refused archive holds no package, answers for none and fails every lookup with the same error", "[io][zip][source]")
{
    const include_tree::tree held;
    for(const std::filesystem::path &archive : refused_archives(held))
    {
        CAPTURE(archive);
        error_sink_test::error_sink heard;
        meios::zip_source zip = opened_at(archive, heard);
        CHECK_FALSE(zip.opened());
        CHECK(zip.packages().empty());
        CHECK_FALSE(zip.answers("arm", ""));
        for(const std::string_view package : {"arm", "absent", ""})
        {
            const meios::source_lookup_result failed = zip.try_locate(package, "");
            REQUIRE_FALSE(failed.has_value());
            CHECK(ends_lookup(failed.error()));
            CHECK(failed.error().native == meios::zip_errc::refused_archive);
        }
        CHECK(heard.errors.size() == 1);

        CHECK_FALSE(zip.locate("arm", "").has_value());
        REQUIRE(heard.errors.size() == 2);
        CHECK(heard.errors[1].message == heard.errors[0].message);
        CHECK(heard.errors[1].code == heard.errors[0].code);
    }
}

TEST_CASE("a layer above a refused archive still answers", "[io][zip][source]")
{
    const include_tree::tree held;
    layered stack;
    stack.directory(copies(held, "high")).source(opened_at(held.root() / "missing.zip", stack.log())).directory(copies(held, "low"));
    for(const std::filesystem::path &each : {documents(held)[0], documents(held)[1], documents(held)[3]})
    {
        CAPTURE(each);
        CHECK(mesh_bytes(stack.load(each), "a") == "high");
    }
    CHECK(mesh_bytes(stack.load(document), "a") == "high");
}

TEST_CASE("a package an opened archive does not hold is served by the lower layer", "[io][zip][source]")
{
    const include_tree::tree held;
    layered stack;
    stack.source(opened_at(held.write("robot.zip", archived(arm())), stack.log())).directory(copies(held, "low"));
    CHECK(mesh_bytes(stack.load(documents(held)[3]), "a") == "low");
    CHECK(mesh_bytes(stack.load(documents(held)[0]), "a") == std::string("solid\0link", 10));
}
