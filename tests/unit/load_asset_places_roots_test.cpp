#include "xacro_include_tree.h"
#include "load_asset_origin_fixture.h"
#include "load_asset_places_fixture.h"

#include <meios/urdf.h>

#include <meios/io/source_stack.h>
#include <meios/io/package_source.h>
#include <meios/io/resolved_asset.h>
#include <meios/io/directory_source.h>

#include <meios/diagnostic/level.h>
#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/diagnostic_code.h>
#include <meios/diagnostic/capturing_log_sink.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <utility>
#include <optional>
#include <filesystem>
#include <functional>
#include <string_view>

using asset_places_fixture::only;
using asset_places_fixture::attempt;
using asset_places_fixture::load_noted;
using asset_places_fixture::part_writing;
using asset_places_fixture::top_over_part;
using asset_places_fixture::warns_of_place;
using asset_origin_fixture::mesh_of;

namespace
{

const std::string found_mesh = "$(find p)/meshes/a.stl";

attempt load_under(const std::filesystem::path &working, const std::filesystem::path &document, std::vector<std::filesystem::path> roots)
{
    const include_tree::working_directory here(working);
    meios::urdf_load_options opts;
    opts.package_roots = std::move(roots);
    return load_noted(document, opts);
}

template<typename Layer>
attempt load_through(const std::filesystem::path &working, const std::filesystem::path &document, const Layer &layer_logging_to)
{
    const include_tree::working_directory here(working);
    std::vector<asset_places_fixture::noted> records;
    meios::log_sink_f inner{asset_places_fixture::recorder{records}};
    meios::capturing_log_sink log{inner};
    meios::source_stack sources{layer_logging_to(log)};
    asset_origin_fixture::load_outcome loaded = meios::load_urdf(document, meios::urdf_load_options{}, sources, log);
    return {std::move(loaded), std::move(records)};
}

void package_at(const include_tree::tree &held, const std::string &root)
{
    held.write(root + "/p/package.xml", "<package format=\"3\"><name>p</name></package>\n");
    held.write(root + "/p/meshes/a.stl", root);
}

std::filesystem::path nested_top(const include_tree::tree &held, std::string_view filename)
{
    held.write("doc/parts/part.xacro", part_writing(filename));
    return held.write("doc/top.xacro", include_tree::robot(include_tree::include("parts/part.xacro")));
}

// Answers the one package `pp` from a plain directory and states no directory, as a caller's own source may.
struct stating_none
{
    static meios::capability_descriptor capabilities()
    {
        return {meios::source_kind::directory, false};
    }

    std::optional<meios::resolved_asset> locate(std::string_view package, std::string_view relative) const
    {
        const std::optional<std::filesystem::path> path = path_of(package, relative);
        return path && std::filesystem::exists(*path) ? std::optional{meios::resolved_asset(*path)} : std::nullopt;
    }

    std::optional<std::filesystem::path> path_of(std::string_view package, std::string_view relative) const
    {
        return package == "pp" ? std::optional{directory / relative} : std::nullopt;
    }

    std::filesystem::path directory;
};

std::vector<std::string> messages(const attempt &made)
{
    std::vector<std::string> texts;
    for(const asset_places_fixture::noted &record : made.records)
        texts.push_back(meios::to_string(record.loc) + ' ' + record.message);
    return texts;
}

}

TEST_CASE("a load of absolute paths gives the same model and records from any working directory", "[urdf][load][mesh]")
{
    const include_tree::tree held;
    const include_tree::tree elsewhere;
    package_at(held, "R");
    for(const std::string at : {"meshes/t.stl", "parts/meshes/t.stl", "R/p/meshes/a.stl"})
        elsewhere.write(at, "decoy");
    held.write("meshes/t.stl", "top");
    held.write("found.xacro", part_writing(found_mesh));
    held.write("parts/part.xacro", include_tree::robot(asset_origin_fixture::link_of("b", asset_origin_fixture::mesh("meshes/t.stl"))));
    const std::filesystem::path document =
            held.write("top.xacro", include_tree::robot(include_tree::include("found.xacro") + include_tree::include("parts/part.xacro") + asset_origin_fixture::joined_to("a", "b")));

    const attempt here  = load_under(held.root(), document, {held.root() / "R"});
    const attempt there = load_under(elsewhere.root(), document, {held.root() / "R"});
    for(const attempt &made : {std::cref(here), std::cref(there)})
    {
        CHECK(mesh_of(held, made.loaded, "a") == "R/p/meshes/a.stl");
        CHECK(mesh_of(held, made.loaded, "b") == "meshes/t.stl");
        CHECK(warns_of_place(made));
    }
    CHECK(messages(here) == messages(there));
}

TEST_CASE("an included find under the caller's relative root resolves with no record, beside the document or not", "[urdf][load][mesh][find]")
{
    const include_tree::tree held;
    package_at(held, "R");
    const auto relative_layer = [](meios::log_sink &log) { return meios::directory_source{"R", log}; };

    for(const std::filesystem::path &document : {nested_top(held, found_mesh), top_over_part(held, found_mesh)})
    {
        INFO(document.string());
        for(const attempt &made : {load_under(held.root(), document, {"R"}), load_through(held.root(), document, relative_layer)})
        {
            CHECK(mesh_of(held, made.loaded, "a") == "R/p/meshes/a.stl");
            CHECK(made.records.empty());
        }
    }
}

TEST_CASE("a hit beside the top-level document warns unless the caller's relative root names that very file", "[urdf][load][mesh][find]")
{
    const include_tree::tree held;
    for(const std::string root : {"R", "S", "doc/R"})
        package_at(held, root);
    held.write("doc/T/p/meshes/a.stl", "led nowhere");
    const std::filesystem::path document = nested_top(held, "R/p/meshes/a.stl");

    for(const std::vector<std::filesystem::path> &roots : {std::vector<std::filesystem::path>{}, {"S"}, {"R"}, {held.root() / "doc" / "R"}})
    {
        INFO((roots.empty() ? "no root" : roots.front().string()));
        const attempt made = load_under(held.root(), document, roots);
        CHECK(mesh_of(held, made.loaded, "a") == "doc/R/p/meshes/a.stl");
        CHECK(warns_of_place(made));
    }
    CHECK(load_under(held.root() / "doc", document, {"R"}).records.empty());
    CHECK(warns_of_place(load_under(held.root(), nested_top(held, "T/p/meshes/a.stl"), {"T"})));
}

TEST_CASE("an included file in the top-level document's own directory gives the records of that place alone", "[urdf][load][mesh][link]")
{
    const include_tree::tree held;
    held.write("meshes/a.stl", "top");
    held.write("sub/other", "");
    held.write("part.xacro", part_writing("meshes/a.stl"));
    held.write("lost.xacro", part_writing("meshes/none.stl"));
    const bool linked = include_tree::linked(held.root(), held.root() / "again");

    for(const std::string at : {"", "./", "sub/../", "again/"})
    {
        if(at == "again/" && !linked)
            continue;
        INFO(at);
        const attempt made = load_noted(held.write("top.xacro", include_tree::robot(include_tree::include(at + "part.xacro"))));
        CHECK(mesh_of(held, made.loaded, "a") == "meshes/a.stl");
        CHECK(made.records.empty());

        const attempt lost = load_noted(held.write("top.xacro", include_tree::robot(include_tree::include(at + "lost.xacro"))));
        REQUIRE(only(lost, meios::level::error, meios::diagnostic_code::unresolved_asset));
        CHECK(lost.records.front().message == "could not resolve asset 'meshes/none.stl'");
    }
}

TEST_CASE("a mesh beside a file a layer stating no directory served resolves there", "[urdf][load][mesh][source]")
{
    const include_tree::tree held;
    const include_tree::tree packages;
    packages.write("pp/urdf/meshes/a.stl", "package");
    packages.write("pp/urdf/part.xacro", part_writing("meshes/a.stl"));
    const std::filesystem::path document = held.write("top.xacro", include_tree::robot(include_tree::include("package://pp/urdf/part.xacro")));

    const attempt made = load_through(held.root(), document, [&packages](meios::log_sink &) { return stating_none{packages.root() / "pp"}; });
    CHECK(mesh_of(packages, made.loaded, "a") == "pp/urdf/meshes/a.stl");
    CHECK(made.records.empty());
}
