#include "record_locations.h"
#include "zip_source_sweep.h"
#include "xacro_include_tree.h"
#include "zip_source_fixture.h"
#include "load_asset_places_fixture.h"
#include "load_served_document_fixture.h"

#include <meios/urdf.h>

#include <meios/urdf/load_into.h>
#include <meios/urdf/load_result.h>

#include <meios/source_zip/zip_errc.h>

#include <meios/io/served_reference.h>

#include <meios/diagnostic/missing_asset.h>
#include <meios/diagnostic/diagnostic_code.h>
#include <meios/diagnostic/captured_diagnostic.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <algorithm>
#include <filesystem>
#include <string_view>

using include_tree::robot;
using include_tree::include;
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

struct road
{
    std::string body;
    std::string damaged;
};

std::string if_there(const std::string &filename)
{
    return "<xacro:include filename=\"" + filename + "\" optional=\"true\"/><link name=\"a\"/>";
}

std::vector<road> roads()
{
    std::vector<road> all{{"<link name=\"a\"/>", "arm/urdf/arm.xacro"}};
    for(const std::string way : {"$(find arm)/", "package://arm/", "../"})
    {
        all.push_back({link_of("a", mesh(way + "meshes/link.stl")), "arm/meshes/link.stl"});
        all.push_back({include(way + "urdf/part.xacro"), "arm/urdf/part.xacro"});
        all.push_back({if_there(way + "urdf/part.xacro"), "arm/urdf/part.xacro"});
#ifdef MEIOS_HAS_YAML
        all.push_back({"<link name=\"${xacro.load_yaml('" + way + "config/name.yaml')['name']}\"/>", "arm/config/name.yaml"});
#endif
    }
    all.push_back({if_there("part.xacro"), "arm/urdf/part.xacro"});
    return all;
}

std::vector<entry> holding(const std::string &body)
{
    return {{"arm/urdf/arm.xacro", robot(body)}, {"arm/urdf/part.xacro", robot("<link name=\"part\"/>")}, {"arm/meshes/link.stl", "solid"}, {"arm/config/name.yaml", "name: yaml\n"}};
}

// Below the archive stands a directory layer that holds every file of it whole.
void over_a_whole_copy(layered &stack, const include_tree::tree &held, const road &each)
{
    for(const entry &one : holding(each.body))
        held.write("low/" + one.name, one.bytes);
    stack.source(opened_at(held.write("robot.zip", flipped(archived(holding(each.body)), each.damaged)), stack.log(), accepting_damage())).directory(held.root() / "low");
}

meios::urdf_load_options tolerant()
{
    meios::urdf_load_options opts;
    opts.strict     = meios::strictness::warn;
    opts.on_missing = meios::missing_asset::warn;
    return opts;
}

void refuses_naming(const attempt &made, const std::string &shown, const std::filesystem::path &low)
{
    zip_source_sweep::clean(made);
    REQUIRE_FALSE(made.loaded.has_value());
    CHECK(zip_source_fixture::blames(made, meios::zip_errc::damaged_entry));
    const auto naming = [&shown](const std::string &message) { return message.find(shown) != std::string::npos; };
    CHECK((naming(made.loaded.error().message) || std::ranges::any_of(made.records, naming, &noted::message)));
    CHECK(std::ranges::none_of(made.records, [&low](const noted &each) { return asset_places_fixture::names(each, low); }));
}

void warned_once(const std::vector<meios::captured_diagnostic> &records, const std::string &shown)
{
    zip_source_sweep::clean("returned record", records);
    REQUIRE(records.size() == 1);
    CHECK(records.front().code == meios::diagnostic_code::unreadable_archive);
    CHECK(records.front().loc.file.generic_string() == shown);
    CHECK(records.front().message.find('\'' + shown + '\'') != std::string::npos);
}

}

TEST_CASE("a load that uses an accepted damaged entry refuses on every road, above a whole copy", "[io][zip][xacro]")
{
    for(const road &each : roads())
        for(const meios::urdf_load_options &opts : {meios::urdf_load_options{}, tolerant()})
        {
            CAPTURE(each.body, each.damaged);
            const include_tree::tree held;
            layered stack;
            over_a_whole_copy(stack, held, each);
            refuses_naming(stack.load(document, opts), "robot.zip!/" + each.damaged, held.root() / "low");
            refuses_naming(stack.load(document, opts), "robot.zip!/" + each.damaged, held.root() / "low");
        }
}

TEST_CASE("a load that does not use the damaged entry succeeds and is told of it", "[io][zip][xacro]")
{
    const road each{link_of("a", mesh("package://arm/meshes/link.stl")), "arm/config/name.yaml"};
    const include_tree::tree held;
    const std::string shown = (held.root() / "robot.zip").generic_string() + "!/" + each.damaged;
    layered loading;
    loading.source(opened_at(held.write("robot.zip", flipped(archived(holding(each.body)), each.damaged)), loading.log(), accepting_damage()));
    const attempt first = loading.load(document);
    zip_source_sweep::clean(first);
    REQUIRE(first.loaded.has_value());
    CHECK(served_document_fixture::mesh_bytes(first, "a") == "solid");
    CHECK_FALSE(has(first.loaded->claims, meios::completeness::parsed));
    warned_once(first.loaded->diagnostics, shown);
    const attempt second = loading.load(document);
    REQUIRE(second.loaded.has_value());
    CHECK(second.records.empty());

    layered handing;
    handing.source(opened_at(held.root() / "robot.zip", handing.log(), accepting_damage()));
    record_locations::gathering_sink sink;
    const meios::load_summary summary = meios::load_urdf_into(document, {}, handing.sources(), sink, handing.log());
    CHECK(sink.kept.links.size() == 1);
    CHECK_FALSE(has(summary.claims, meios::completeness::parsed));
    warned_once(summary.diagnostics, shown);
}

TEST_CASE("no file under a relative package root stands in for a damaged one beside its document", "[io][zip][xacro]")
{
    const include_tree::tree held;
    std::vector<entry> entries = holding(link_of("a", mesh("../ws/link.stl")));
    entries.push_back({"arm/ws/link.stl", "beside"});
    held.write("ws/link.stl", "elsewhere");
    held.write("here/robot.zip", flipped(archived(entries), "arm/ws/link.stl"));
    const include_tree::working_directory here(held.root() / "here");
    layered stack;
    stack.source(opened_at("robot.zip", stack.log(), accepting_damage()));
    meios::urdf_load_options opts;
    opts.package_roots = {"../ws"};
    refuses_naming(stack.load(document, opts), "robot.zip!/arm/ws/link.stl", held.root() / "ws");
}
