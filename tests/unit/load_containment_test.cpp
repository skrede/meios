#include "xacro_read_probe.h"
#include "xacro_include_tree.h"
#include "colcon_install_tree.h"
#include "load_beside_root_fixture.h"

#include <meios/urdf.h>

#include <meios/io/source_stack.h>
#include <meios/io/directory_source.h>

#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/diagnostic_code.h>
#include <meios/diagnostic/capturing_log_sink.h>
#include <meios/diagnostic/captured_diagnostic.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <optional>
#include <algorithm>
#include <filesystem>

namespace
{

using load_outcome = meios::expected<meios::load_result, meios::load_error>;

meios::urdf_load_options rooted_at(const std::filesystem::path &root)
{
    meios::urdf_load_options opts;
    opts.package_roots = {root};
    return opts;
}

std::string stl()
{
    return "solid a\nendsolid a\n";
}

bool uncontained(const meios::captured_diagnostic &record)
{
    return record.code == meios::diagnostic_code::uncontained_asset;
}

}

TEST_CASE("a package mesh of a merged symlink install resolves into its package's sources through the install's share", "[urdf][load][mesh][link]")
{
    const include_tree::tree held;
    const std::filesystem::path share = colcon_install::merged(held, {{"a", {{"meshes/a.stl", stl()}}}});
    if(share.empty())
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }

    const load_outcome loaded = meios::load_urdf(beside_root_fixture::mesh_document(held, "package://a/meshes/a.stl"), rooted_at(share));
    REQUIRE(beside_root_fixture::resolves_to(loaded, colcon_install::sources(held, "a") / "meshes/a.stl"));
}

TEST_CASE("an absolute mesh of a merged symlink install under a configured package root resolves into its package's sources under a caller's own source stack",
          "[urdf][load][mesh][link]")
{
    const include_tree::tree held;
    const std::filesystem::path share = colcon_install::merged(held, {{"a", {{"meshes/a.stl", stl()}}}});
    if(share.empty())
        SKIP("this host cannot create a symlink");

    meios::log_sink silent;
    meios::capturing_log_sink log{silent};
    meios::source_stack sources;
    const std::filesystem::path document = beside_root_fixture::mesh_document(held, (share / "a/meshes/a.stl").generic_string());
    const load_outcome loaded            = meios::load_urdf(document, rooted_at(share), sources, log);
    INFO((loaded ? std::string{} : loaded.error().message));
    REQUIRE(beside_root_fixture::resolves_to(loaded, colcon_install::sources(held, "a") / "meshes/a.stl"));
}

TEST_CASE("a package mesh the build generated and the install links to refuses as uncontained", "[urdf][load][mesh][link]")
{
    const include_tree::tree held;
    const std::filesystem::path share = colcon_install::merged(held, {{"a", {}}});
    if(share.empty() || !colcon_install::generated(held, share, "a", "meshes/gen.stl", stl()))
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }

    const load_outcome refused = meios::load_urdf(beside_root_fixture::mesh_document(held, "package://a/meshes/gen.stl"), rooted_at(share));
    REQUIRE_FALSE(refused.has_value());
    REQUIRE(refused.error().code == meios::diagnostic_code::uncontained_asset);
}

TEST_CASE("a bundle destination escaping the output directory refuses as uncontained, and one inside it names a path under it", "[io][bundle]")
{
    const include_tree::tree held;
    const std::filesystem::path out = held.root() / "out";
    std::vector<xacro_probe::captured> records;
    meios::log_sink_f log{xacro_probe::recorder{records}};

    CHECK_FALSE(meios::detail::contained_candidate(out, "", "../escape.stl", log).has_value());
    CHECK(xacro_probe::coded(records, meios::diagnostic_code::uncontained_asset) == 1);
    const std::optional<std::filesystem::path> inside = meios::detail::contained_candidate(out, "", "meshes/a.stl", log);
    REQUIRE(inside.has_value());
    CHECK(*inside == std::filesystem::weakly_canonical(out / "meshes/a.stl"));
    CHECK(records.size() == 1);
}

TEST_CASE("a package mesh under a package root that does not exist is a missing asset, never an uncontained one", "[urdf][load][mesh]")
{
    const include_tree::tree held;
    const load_outcome missing = meios::load_urdf(beside_root_fixture::mesh_document(held, "package://a/meshes/a.stl"), rooted_at(held.root() / "absent"));
    REQUIRE_FALSE(missing.has_value());
    REQUIRE(missing.error().code == meios::diagnostic_code::unresolved_asset);
    CHECK(std::ranges::none_of(missing.error().diagnostics, uncontained));
}
