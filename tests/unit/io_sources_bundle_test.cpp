#include "io_sources_fixture.h"

#include <meios/io/bundle_source.h>
#include <meios/io/source_lookup.h>
#include <meios/io/package_source.h>
#include <meios/io/resolved_asset.h>

#include <meios/diagnostic/level.h>
#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/diagnostic_code.h>
#include <meios/diagnostic/operation_failure.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <cstddef>
#include <fstream>
#include <optional>
#include <filesystem>
#include <system_error>

static_assert(meios::package_source<meios::bundle_source>);
static_assert(meios::provides_path<meios::bundle_source>);
static_assert(meios::provides_typed_lookup<meios::bundle_source>);

namespace
{

// A sibling of the fresh root, so an escape names a file that exists outside it and nothing of the host's.
std::filesystem::path escape_target(const std::filesystem::path &root)
{
    const std::filesystem::path sibling = root.parent_path() / (root.filename().string() + "-outside.stl");
    std::ofstream(sibling) << "outside";
    return sibling;
}

}

TEST_CASE("a relative bundle root resolves an in-root asset and still refuses an escape", "[io][sources][bundle]")
{
    const std::filesystem::path root    = seed_root();
    const std::filesystem::path outside = escape_target(root);
    std::error_code ec;
    const std::filesystem::path expected = std::filesystem::weakly_canonical(root / "pkg" / "meshes" / "x.stl", ec);
    event_log events;
    meios::log_sink_f log{capture{events}};
    meios::log_sink &seam = log;

    const std::filesystem::path saved = std::filesystem::current_path();
    std::filesystem::current_path(root.parent_path());
    meios::bundle_source source{root.filename(), seam};
    const std::optional<meios::resolved_asset> hit   = source.locate("pkg", "meshes/x.stl");
    const std::optional<std::filesystem::path> named = source.path_of("pkg", "meshes/x.stl");
    const bool escaped                               = source.locate("pkg", "../../" + outside.filename().string()).has_value();
    const std::size_t refusals                       = count_code(events, meios::level::error, meios::diagnostic_code::uncontained_asset);
    const bool missed                                = source.locate("pkg", "../../" + root.filename().string() + "-absent.stl").has_value();
    const std::size_t after                          = count_code(events, meios::level::error, meios::diagnostic_code::uncontained_asset);
    std::filesystem::current_path(saved);
    std::filesystem::remove_all(root);
    std::filesystem::remove(outside);

    REQUIRE_FALSE(ec);
    REQUIRE(hit.has_value());
    REQUIRE(hit->path() == expected);
    REQUIRE(named == expected);
    REQUIRE_FALSE(escaped);
    REQUIRE(refusals == 1);
    REQUIRE_FALSE(missed);
    REQUIRE(after == 1);
}

TEST_CASE("bundle_source resolves in-root and rejects escape like directory_source", "[io][sources][bundle]")
{
    const std::filesystem::path root    = seed_root();
    const std::filesystem::path outside = escape_target(root);
    event_log events;
    meios::log_sink_f log{capture{events}};
    meios::log_sink &seam = log;
    meios::bundle_source source{root, seam};

    REQUIRE(source.capabilities().kind == meios::source_kind::bundle);
    REQUIRE(source.locate("pkg", "meshes/x.stl").has_value());
    REQUIRE_FALSE(source.locate("pkg", "../../" + outside.filename().string()).has_value());
    REQUIRE(count_code(events, meios::level::error, meios::diagnostic_code::uncontained_asset) == 1);
    REQUIRE_FALSE(source.locate("pkg", "../../" + root.filename().string() + "-absent.stl").has_value());
    REQUIRE(count_code(events, meios::level::error, meios::diagnostic_code::uncontained_asset) == 1);

    std::filesystem::remove_all(root);
    std::filesystem::remove(outside);
}

TEST_CASE("a bundle's typed lookup answers a file linked out of its root as a containment refusal and logs nothing", "[io][sources][bundle]")
{
    const std::filesystem::path root    = seed_root();
    const std::filesystem::path outside = fresh_dir();
    std::filesystem::create_directories(outside);
    std::ofstream(outside / "f.stl") << "mesh-bytes";
    std::error_code linking;
    std::filesystem::create_symlink(outside / "f.stl", root / "pkg" / "f.stl", linking);
    event_log events;
    meios::log_sink_f log{capture{events}};
    meios::log_sink &seam = log;
    meios::bundle_source source{root, seam};

    const meios::source_lookup_result refused        = source.try_locate("pkg", "f.stl");
    const std::size_t typed                          = events.size();
    const bool located                               = source.locate("pkg", "f.stl").has_value();
    const meios::source_lookup_result in_root        = source.try_locate("pkg", "meshes/x.stl");
    const std::optional<meios::resolved_asset> named = source.locate("pkg", "meshes/x.stl");
    std::filesystem::remove_all(root);
    std::filesystem::remove_all(outside);
    if(linking)
        SKIP("this host cannot create a symlink");

    REQUIRE_FALSE(refused.has_value());
    CHECK(refused.error().operation == meios::operation_kind::contain);
    CHECK(typed == 0);
    CHECK_FALSE(located);
    CHECK(count_code(events, meios::level::error, meios::diagnostic_code::uncontained_asset) == 1);
    REQUIRE(in_root.has_value());
    REQUIRE(in_root->has_value());
    REQUIRE(named.has_value());
    CHECK((*in_root)->path() == named->path());
}
