#include "source_lookup_fixture.h"

#include <meios/io/source_stack.h>
#include <meios/io/memory_source.h>
#include <meios/io/bundle_source.h>
#include <meios/io/package_source.h>
#include <meios/io/directory_source.h>

#include <meios/diagnostic/log_sink.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <optional>
#include <filesystem>

namespace
{
using acquisition_test::answer;
using acquisition_test::real_path;
using acquisition_test::errored;
using acquisition_test::legacy_source;
using acquisition_test::make_tree;
using acquisition_test::record;
using acquisition_test::recorder;
using acquisition_test::seed;
using acquisition_test::typed_source;
}

static_assert(meios::package_source<legacy_source>);
static_assert(meios::package_source<typed_source>);
static_assert(!meios::provides_typed_lookup<legacy_source>);
static_assert(meios::provides_typed_lookup<typed_source>);

TEST_CASE("typed lookup survives erasure while legacy lookup adapts", "[io][lookup]")
{
    meios::source_handle legacy{legacy_source{"legacy"}};
    meios::source_handle found{typed_source{answer::found, "typed", 0}};
    meios::source_handle absent{typed_source{answer::absent, "", 0}};
    meios::source_handle failed{typed_source{answer::failed, "", 17}};

    REQUIRE(legacy.try_locate("pkg", "file")->value().path() == "legacy");
    REQUIRE(found.try_locate("pkg", "file")->value().path() == "typed");
    REQUIRE_FALSE(absent.try_locate("pkg", "file")->has_value());
    REQUIRE(failed.try_locate("pkg", "file").error().native.value() == 17);
}

TEST_CASE("ordered lookup preserves first hit and successful shadows", "[io][lookup]")
{
    std::vector<record> records;
    meios::log_sink_f log{recorder{records}};
    meios::source_stack stack{legacy_source{"high"}, typed_source{answer::failed, "", 31}, typed_source{answer::found, "low", 0}, typed_source{answer::found, "lowest", 0}};

    const meios::source_lookup_result hit = stack.try_locate("pkg", "file", log);

    REQUIRE(hit->value().path() == "high");
    REQUIRE(records.size() == 2);
    REQUIRE(records.front().level == meios::level::info);
    REQUIRE(records.back().level == meios::level::info);
}

TEST_CASE("ordered traversal recovers with one warning and otherwise retains the first failure", "[io][lookup]")
{
    std::vector<record> records;
    meios::log_sink_f log{recorder{records}};
    meios::source_stack recovered{typed_source{answer::failed, "", 17}, typed_source{answer::found, "recovered", 0}};
    meios::source_stack failed{typed_source{answer::failed, "", 17}, typed_source{answer::failed, "", 19}};
    meios::source_stack failed_then_miss{typed_source{answer::failed, "", 23}, typed_source{answer::absent, "", 0}};
    meios::source_stack absent{typed_source{answer::absent, "", 0}, legacy_source{""}};

    REQUIRE(recovered.try_locate("pkg", "file", log)->value().path() == "recovered");
    REQUIRE(records.size() == 1);
    REQUIRE(records.front().level == meios::level::warn);
    REQUIRE(records.front().cause->native.value() == 17);
    REQUIRE(failed.try_locate("pkg", "file", log).error().native.value() == 17);
    REQUIRE(failed_then_miss.try_locate("pkg", "file", log).error().native.value() == 23);
    REQUIRE_FALSE(absent.try_locate("pkg", "file", log)->has_value());
}

TEST_CASE("built-in source hits carry root-relative authorization", "[io][lookup]")
{
    const meios::scratch_dir tree = make_tree();
    seed(tree.path() / "pkg" / "meshes" / "x.stl");
    std::vector<record> records;
    meios::log_sink_f log{recorder{records}};
    meios::log_sink &seam = log;
    meios::directory_source directory{tree.path(), seam};
    meios::bundle_source bundle{tree.path(), seam};
    meios::memory_source memory{seam};
    memory.add("pkg", "meshes/x.stl", "mesh-bytes");
    const std::vector<std::optional<meios::resolved_asset>> hits = {directory.locate("pkg", "meshes/x.stl"), directory.try_locate("pkg", "meshes/x.stl").value(),
                                                                    bundle.locate("pkg", "meshes/x.stl"), memory.locate("pkg", "meshes/x.stl"), memory.locate("pkg", "meshes/x.stl")};
    for(const std::optional<meios::resolved_asset> &hit : hits)
    {
        REQUIRE(hit.has_value());
        REQUIRE(hit->source_root().has_value());
        REQUIRE(*hit->source_relative() == std::filesystem::path("pkg") / "meshes" / "x.stl");
        REQUIRE(real_path(*hit->source_root() / *hit->source_relative()) == real_path(hit->path()));
    }
    REQUIRE(*hits.front()->source_root() == std::filesystem::weakly_canonical(tree.path()));
    REQUIRE_FALSE(directory.try_locate("absent-package", "absent-file")->has_value());
    REQUIRE_FALSE(errored(records));
}
