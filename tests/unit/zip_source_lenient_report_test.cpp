#include "zip_source_sweep.h"
#include "xacro_include_tree.h"
#include "zip_source_fixture.h"
#include "load_asset_places_fixture.h"
#include "load_served_document_fixture.h"

#include <meios/urdf.h>
#include <meios/bundle.h>

#include <meios/io/served_reference.h>

#include <meios/diagnostic/level.h>
#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/missing_asset.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstdint>
#include <algorithm>
#include <filesystem>
#include <string_view>

using zip_source_fixture::entry;
using zip_source_fixture::flipped;
using zip_source_fixture::archived;
using zip_source_fixture::opened_at;
using zip_source_fixture::accepting_damage;
using asset_origin_fixture::mesh;
using asset_origin_fixture::link_of;
using asset_places_fixture::noted;
using asset_places_fixture::attempt;
using served_document_fixture::layered;

namespace
{

const meios::served_reference document{"arm", "urdf/arm.xacro"};

std::string archive_of(const std::string &body, const std::vector<std::string> &damaged)
{
    std::string archive = archived({{"arm/urdf/arm.xacro", include_tree::robot(body)},
                                    {"arm/meshes/one.stl", "solid one"},
                                    {"arm/meshes/two.stl", "solid two"},
                                    {"arm/meshes/three.stl", "solid three"},
                                    {"arm/meshes/name.mtl", "newmtl red"}});
    for(const std::string &each : damaged)
        archive = flipped(archive, each);
    return archive;
}

bool holds(const noted &record, std::string_view text)
{
    return record.message.find(text) != std::string::npos;
}

// Answers one child for every mesh, in the way a scanner names a material file.
struct naming_scanner
{
    std::vector<std::string> scan(const meios::resolved_asset &, meios::log_sink &) const
    {
        return {"name.mtl"};
    }
};

}

TEST_CASE("a load that goes on past two damaged entries of one package names each by its own reference", "[io][zip][display]")
{
    const include_tree::tree held;
    const std::string body = link_of("a", mesh("package://arm/meshes/one.stl")) + link_of("b", mesh("../meshes/two.stl")) + link_of("c", mesh("$(find arm)/meshes/three.stl")) +
            asset_origin_fixture::joined_to("a", "b") + asset_origin_fixture::joined_to("a", "c");
    layered stack;
    stack.source(opened_at(held.write("robot.zip", archive_of(body, {"arm/meshes/one.stl", "arm/meshes/two.stl", "arm/meshes/three.stl"})), stack.log(), accepting_damage()));
    meios::urdf_load_options opts;
    opts.strict     = meios::strictness::warn;
    opts.on_missing = meios::missing_asset::warn;
    for(std::int32_t round = 0; round < 2; ++round)
    {
        const attempt made = stack.load(document, opts);
        zip_source_sweep::clean(made);
        CHECK_FALSE(made.loaded.has_value());
        CHECK(std::ranges::count(made.records, meios::level::warn, &noted::level) == (round == 0 ? 3 : 0));
        for(const std::string name : {"one", "two", "three"})
        {
            CAPTURE(name);
            const std::string shown = "robot.zip!/arm/meshes/" + name + ".stl";
            CHECK(std::ranges::any_of(made.records, [&shown](const noted &each) { return each.level == meios::level::error && holds(each, shown); }));
            for(const noted &each : made.records)
                if(holds(each, "meshes/" + name + ".stl'"))
                {
                    INFO(each.message);
                    CHECK(holds(each, shown));
                    CHECK(std::ranges::count(each.message, '!') == 1);
                }
        }
    }
}

TEST_CASE("a bundle reports a damaged file that a mesh of the model names", "[io][zip][bundle]")
{
    const include_tree::tree held;
    layered stack;
    const std::string archive = archive_of(link_of("a", mesh("package://arm/meshes/one.stl")), {"arm/meshes/name.mtl"});
    stack.source(opened_at(held.write("robot.zip", archive), stack.log(), accepting_damage()));
    const attempt made = stack.load(document);
    REQUIRE(made.loaded.has_value());

    std::vector<noted> records;
    meios::log_sink_f log{asset_places_fixture::recorder{records}};
    meios::scanner_registry registry;
    registry.register_scanner("stl", meios::scanner_handle(naming_scanner{}));
    meios::emit_result out{};
    bundle_to_folder(made.loaded->robot, stack.sources(), registry, {held.root() / "out", "bot", {false}, false}, out, log);
    zip_source_sweep::clean("heard", records);
    CHECK(std::ranges::any_of(records, [](const noted &each) { return each.level == meios::level::error && holds(each, "robot.zip!/arm/meshes/name.mtl"); }));
}
