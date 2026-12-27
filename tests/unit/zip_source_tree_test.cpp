#include "error_sink.h"
#include "xacro_include_tree.h"
#include "zip_source_fixture.h"

#include <meios/source_zip/zip_errc.h>
#include <meios/source_zip/zip_layout.h>
#include <meios/source_zip/zip_source.h>

#include <meios/io/source_handle.h>
#include <meios/io/unpacked_tree.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <utility>
#include <filesystem>
#include <string_view>

using zip_source_fixture::arm;
using zip_source_fixture::entry;
using zip_source_fixture::opened;
using zip_source_fixture::flipped;
using zip_source_fixture::archived;
using meios::detail::unpacked_kind;
using meios::detail::unpacked_name;
using meios::detail::unpacked_tree;

namespace
{

std::vector<entry> two_packages()
{
    std::vector<entry> entries = arm();
    entries.push_back({"arm/meshes.txt", "beside the folder"});
    entries.push_back({"base/meshes/link.stl", "solid base"});
    return entries;
}

unpacked_tree &tree_of(const meios::source_handle &zip)
{
    return unpacked_by(zip).value().get();
}

unpacked_kind kind_at(unpacked_tree &tree, std::string_view rest)
{
    INFO("asked for \"" << rest << '"');
    const meios::expected<unpacked_kind, meios::operation_failure> answer = tree.at(rest);
    REQUIRE(answer.has_value());
    return *answer;
}

std::vector<std::string> spelled(const std::vector<unpacked_name> &names)
{
    std::vector<std::string> text;
    for(const unpacked_name &each : names)
        text.push_back(each.name + (each.folder ? "/" : ""));
    return text;
}

}

TEST_CASE("a zip's tree answers for a path from the archive's names, stepping between packages", "[io][zip]")
{
    const include_tree::tree held;
    error_sink_test::error_sink heard;
    const meios::source_handle zip{opened(held, two_packages(), heard)};
    unpacked_tree &tree = tree_of(zip);

    CHECK(tree.root() == statement_of(zip).directories.at(0));
    for(const std::string_view file : {"arm/meshes/link.stl", "base/../arm/./urdf/../meshes/link.stl", "arm/meshes/../../base/meshes/link.stl"})
        CHECK(kind_at(tree, file) == unpacked_kind::file);
    for(const std::string_view folder : {"", ".", "arm", "arm/", "arm/materials/textures", "arm/.."})
        CHECK(kind_at(tree, folder) == unpacked_kind::directory);
    for(const std::string_view absent :
        {"ARM", "arm/Meshes/link.stl", "arm/missing/../meshes/link.stl", "missing/../arm/meshes/link.stl", "arm/meshes/link.stl/", "../arm", "arm/meshes/link.stl/x"})
        CHECK(kind_at(tree, absent) == unpacked_kind::missing);
    CHECK(heard.errors.empty());
}

TEST_CASE("a zip's tree unpacks each package a path enters and no other", "[io][zip]")
{
    const include_tree::tree held;
    error_sink_test::error_sink heard;
    const meios::source_handle zip{opened(held, two_packages(), heard)};
    unpacked_tree &tree = tree_of(zip);

    CHECK(kind_at(tree, "arm/missing.stl") == unpacked_kind::missing);
    CHECK(std::filesystem::exists(tree.root() / "arm"));
    CHECK_FALSE(std::filesystem::exists(tree.root() / "base"));
    CHECK(kind_at(tree, "base/../arm") == unpacked_kind::directory);
    CHECK(std::filesystem::exists(tree.root() / "base"));
}

TEST_CASE("a path entering a damaged package fails, one it does not hold included", "[io][zip]")
{
    const include_tree::tree held;
    error_sink_test::error_sink heard;
    const meios::source_handle zip{zip_source_fixture::opened_at(held.write("robot.zip", flipped(archived(two_packages()), "base/meshes/link.stl")), heard)};
    unpacked_tree &tree = tree_of(zip);

    for(const std::string_view rest : {"base", "base/missing.stl", "arm/../base/meshes/link.stl", "base/../arm"})
    {
        const meios::expected<unpacked_kind, meios::operation_failure> answer = tree.at(rest);
        REQUIRE_FALSE(answer.has_value());
        CHECK(answer.error().native == meios::zip_errc::damaged_package);
    }
    CHECK(kind_at(tree, "arm") == unpacked_kind::directory);
    CHECK(heard.errors.size() == 1);
}

TEST_CASE("a zip's tree lists a folder from the archive, unpacking nothing", "[io][zip]")
{
    const include_tree::tree held;
    error_sink_test::error_sink heard;
    const meios::source_handle zip{opened(held, two_packages(), heard)};
    const unpacked_tree &tree = tree_of(zip);

    CHECK(spelled(tree.listed("")) == std::vector<std::string>{"arm/", "base/"});
    CHECK(spelled(tree.listed("arm")) == std::vector<std::string>{"materials/", "meshes.txt", "meshes/", "urdf/"});
    CHECK(spelled(tree.listed("arm/urdf/../meshes")) == std::vector<std::string>{"link.stl"});
    for(const std::string_view rest : {"ARM", "arm/meshes/link.stl", "arm/missing", "../arm"})
        CHECK(tree.listed(rest).empty());
    CHECK(std::filesystem::is_empty(tree.root()));
}

TEST_CASE("a zip's tree shows a path by its whole name in the archive", "[io][zip]")
{
    const include_tree::tree held;
    error_sink_test::error_sink heard;
    const std::string archive = archived({{"ws/arm/meshes/link.stl", "solid"}});
    const std::string display = (held.root() / "robot.zip").generic_string() + "!/ws/arm";
    const auto shows          = [&](const meios::zip_layout &layout, const std::string &package)
    {
        const meios::source_handle zip{opened(held, archive, layout, heard)};
        const unpacked_tree &tree = tree_of(zip);
        CHECK(tree.shown(package + "/meshes/link.stl") == display + "/meshes/link.stl");
        CHECK(tree.shown(package + "/meshes") == display + "/meshes");
        CHECK(tree.shown(package + "/missing.stl") == display + "/missing.stl");
        CHECK(tree.shown(package) == display);
    };
    shows(meios::zip_layout::by_folder("ws"), "arm");
    shows(meios::zip_layout::one_package("limb", "ws/arm"), "limb");
}

TEST_CASE("a refused archive offers no tree", "[io][zip]")
{
    const include_tree::tree held;
    error_sink_test::error_sink heard;
    CHECK_FALSE(unpacked_by(meios::source_handle{zip_source_fixture::opened_at(held.write("robot.zip", "no archive"), heard)}).has_value());
}
