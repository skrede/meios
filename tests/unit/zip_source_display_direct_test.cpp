#include "record_locations.h"
#include "zip_source_sweep.h"
#include "xacro_include_tree.h"
#include "zip_source_fixture.h"
#include "load_asset_places_fixture.h"
#include "load_served_document_fixture.h"

#include <meios/urdf.h>
#include <meios/xacro.h>
#include <meios/bundle.h>

#include <meios/io/source_stack.h>

#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/completeness.h>
#include <meios/diagnostic/missing_asset.h>
#include <meios/diagnostic/diagnostic_code.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <algorithm>
#include <stdexcept>
#include <filesystem>

using include_tree::robot;
using zip_source_fixture::entry;
using asset_places_fixture::noted;
using served_document_fixture::layered;

namespace
{

const std::string defective = "<robot name=\"r\">\n<link name=\"a\"><visual><geometry><mesh filename=\"../meshes/none.stl\"/></geometry></visual></link>\n"
                              "<link name=\"b\"><inertial><mass value=\"heavy\"/></inertial></link>\n"
                              "<joint name=\"j\" type=\"fixed\"><parent link=\"a\"/><child link=\"b\"/></joint></robot>";

const std::vector<entry> archive{{"arm/urdf/arm.urdf", defective},
                                 {"arm/urdf/arm.xacro", robot("\n" + include_tree::include("part.xacro"))},
                                 {"arm/urdf/part.xacro", robot("\n\n<link name=\"${nothing}\"/>")},
                                 {"arm/meshes/link.stl", "solid"}};

// One stack over the archive or over its directory, and what a caller hears from the pieces it drives over it.
struct driven
{
    explicit driven(bool zipped)
            : held()
            , stack()
            , records()
            , log(asset_places_fixture::recorder{records})
    {
        for(const entry &one : archive)
            held.write("ws/" + one.name, one.bytes);
        if(zipped)
            stack.source(zip_source_fixture::opened(held, archive, stack.log()));
        else
            stack.directory(held.root() / "ws");
    }

    std::filesystem::path path(const std::string &relative)
    {
        return stack.sources().layers().front().path_of("arm", relative).value();
    }

    std::string shown(const std::string &relative) const
    {
        return (held.root() / "robot.zip").generic_string() + "!/arm/" + relative;
    }

    include_tree::tree held;
    layered stack;
    std::vector<noted> records;
    meios::log_sink_f<asset_places_fixture::recorder> log;
};

template<typename Sink>
meios::completeness parsed(driven &over, Sink &sink, meios::missing_asset policy)
{
    meios::core_evaluator eval;
    meios::parse_context context{over.stack.sources(),      eval, over.log, policy, meios::topology_policy::warn, meios::material_policy::warn, meios::strictness::warn,
                                 over.path("urdf/arm.urdf")};
    meios::basic_parser<meios::urdf_reader> parser(context);
    parser.parse(defective, sink);
    return context.withheld;
}

const noted &coded(const std::vector<noted> &records, meios::diagnostic_code code)
{
    const auto found = std::ranges::find(records, code, &noted::code);
    REQUIRE(found != records.end());
    return *found;
}

struct refusing_sink : record_locations::gathering_sink
{
    void on_joint(const meios::joint<> &)
    {
        throw std::runtime_error("no joints here");
    }
};

}

TEST_CASE("a parser a caller drives over a zip names the entry in its records and in the locations it delivers", "[io][zip][display]")
{
    using enum meios::diagnostic_code;
    driven zip(true);
    record_locations::gathering_sink sink;
    parsed(zip, sink, meios::missing_asset::warn);
    zip_source_sweep::clean("heard", zip.records);
    CHECK(zip_source_sweep::located(coded(zip.records, unresolved_asset).loc) == zip.shown("urdf/arm.urdf:2"));
    CHECK(zip_source_sweep::located(coded(zip.records, invalid_number).loc) == zip.shown("urdf/arm.urdf:3"));
    REQUIRE_FALSE(record_locations::located(sink.kept).empty());
    for(const record_locations::named_location &each : record_locations::located(sink.kept))
        CHECK(each.at.file.generic_string() == zip.shown("urdf/arm.urdf"));

    driven plain(false);
    record_locations::gathering_sink beside;
    parsed(plain, beside, meios::missing_asset::warn);
    CHECK(zip_source_sweep::told(plain.records, zip_source_sweep::spellings(plain.held.root() / "ws")) ==
          zip_source_sweep::told(zip.records, {(zip.held.root() / "robot.zip").generic_string() + "!/"}));
    for(const record_locations::named_location &each : record_locations::located(beside.kept))
        CHECK(each.at.file == plain.path("urdf/arm.urdf"));
}

TEST_CASE("a skipped asset gives up the same claim over a zip as over a directory, also where the sink throws", "[io][zip][display]")
{
    driven zip(true);
    driven plain(false);
    record_locations::gathering_sink sink;
    const meios::completeness withheld = parsed(plain, sink, meios::missing_asset::skip);
    CHECK(withheld != meios::completeness::none);
    CHECK(parsed(zip, sink, meios::missing_asset::skip) == withheld);

    meios::core_evaluator eval;
    meios::parse_context context{
            zip.stack.sources(),      eval, zip.log, meios::missing_asset::skip, meios::topology_policy::warn, meios::material_policy::warn, meios::strictness::warn,
            zip.path("urdf/arm.urdf")};
    refusing_sink refusing;
    CHECK_THROWS_AS(meios::basic_parser<meios::urdf_reader>(context).parse(defective, refusing), std::runtime_error);
    CHECK(context.withheld == withheld);
}

TEST_CASE("an expansion a caller drives over a zip returns an error naming the entry at fault", "[io][zip][display]")
{
    driven zip(true);
    const include_tree::expansion_result out = include_tree::expand_file(zip.path("urdf/arm.xacro"), zip.stack.sources(), zip.log);
    REQUIRE_FALSE(out.has_value());
    zip_source_sweep::clean("returned error", out.error());
    zip_source_sweep::clean("heard", zip.records);
    CHECK(zip_source_sweep::located(out.error().loc) == zip.shown("urdf/part.xacro:3"));
    CHECK(zip_source_sweep::located(zip.records.back().loc) == zip.shown("urdf/part.xacro:3"));
}

TEST_CASE("a substitution a caller drives over a zip names the entry, refused or left as written", "[io][zip][display]")
{
    driven zip(true);
    const meios::eval_scope scope;
    const std::filesystem::path document = zip.path("urdf/arm.xacro");
    const auto refused                   = meios::substitute("$(find nowhere) of $(find arm)", scope, zip.stack.sources(), document, zip.log);
    REQUIRE_FALSE(refused.has_value());
    zip_source_sweep::clean("returned error", refused.error());
    zip_source_sweep::clean("heard", zip.records);
    CHECK(refused.error().loc.file.generic_string() == zip.shown("urdf/arm.xacro"));
    CHECK(zip.records.back().loc.file.generic_string() == zip.shown("urdf/arm.xacro"));

    zip.records.clear();
    const auto kept = meios::substitute("${lambda: 1}", scope, zip.stack.sources(), document, meios::eval_policy::warn, {}, zip.log);
    REQUIRE(kept.has_value());
    zip_source_sweep::clean("heard", zip.records);
    REQUIRE_FALSE(zip.records.empty());
    CHECK(zip.records.back().message.ends_with(" in " + zip.shown("urdf/arm.xacro")));
}

TEST_CASE("a manifest builder a caller drives names the entries, and a writer handed a path alone names that path", "[io][zip][display]")
{
    driven zip(true);
    meios::manifest_builder builder("bot", meios::collision_options{false}, zip.stack.sources(), zip.log);
    builder.add_reference({"package://arm/meshes/link.stl", zip.path("meshes/link.stl").string(), false});
    builder.add_reference({"package://arm/meshes/link.stl", zip.path("urdf/arm.urdf").string(), false});
    zip_source_sweep::clean("heard", zip.records);
    REQUIRE(zip.records.size() == 1);
    CHECK(asset_places_fixture::slashed(zip.records.front().message).find("'" + zip.shown("urdf/arm.urdf") + "'") != std::string::npos);

    zip.records.clear();
    const std::filesystem::path gone = zip.path("meshes/link.stl");
    std::filesystem::remove(gone);
    meios::package_writer(zip.held.root() / "out", zip.log).write("bot.urdf", "<robot/>", builder.manifest(), false);
    CHECK(std::ranges::any_of(zip.records, [&gone](const noted &each) { return asset_places_fixture::names(each, gone); }));
}
