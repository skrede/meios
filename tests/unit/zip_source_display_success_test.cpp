#include "record_locations.h"
#include "zip_source_sweep.h"
#include "xacro_include_tree.h"
#include "zip_source_fixture.h"
#include "load_asset_places_fixture.h"
#include "load_served_document_fixture.h"

#include <meios/urdf.h>

#include <meios/urdf/load_into.h>
#include <meios/urdf/load_result.h>

#include <meios/io/served_reference.h>

#include <meios/diagnostic/missing_asset.h>
#include <meios/diagnostic/diagnostic_code.h>
#include <meios/diagnostic/topology_policy.h>
#include <meios/diagnostic/captured_diagnostic.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <algorithm>
#include <filesystem>

using include_tree::robot;
using zip_source_fixture::entry;
using asset_origin_fixture::mesh;
using asset_origin_fixture::link_of;
using served_document_fixture::layered;

namespace
{

enum class place
{
    unlocated,
    in_document,
    nowhere,
};

// A load that succeeds and reports one thing: a record whose message holds the text and which stands at the place.
struct row
{
    std::string holds;
    std::string document;
    place at;
    bool shadowed;
};

const std::string opening = "<robot name=\"r\" xmlns:sim=\"urn:sim\" sim:kind=\"arm\">\n";

std::vector<row> rows()
{
    return {{"also resolved by lower-precedence layer", robot(link_of("a", mesh("package://arm/meshes/link.stl"))), place::unlocated, true},
            {"read of environment variable", robot("<link name=\"$(optenv MEIOS_PROBE_UNSET a)\"/>"), place::unlocated, false},
            {"could not resolve asset", opening + link_of("a", mesh("package://arm/meshes/none.stl")) + "</robot>", place::in_document, false},
            {"root", opening + "<link name=\"a\"/>\n<link name=\"b\"/></robot>", place::in_document, false}};
}

const row undelivered_part{"not delivered", opening + "<link name=\"a\"><sim:part tag=\"x\"><sim:inner tag=\"y\"/></sim:part></link></robot>", place::nowhere, false};

std::vector<entry> archive_of(const row &each)
{
    return {{"arm/urdf/arm.xacro", each.document}, {"arm/meshes/link.stl", "solid"}};
}

meios::urdf_load_options lenient()
{
    meios::urdf_load_options opts;
    opts.on_missing = meios::missing_asset::warn;
    opts.topology   = meios::topology_policy::warn;
    return opts;
}

// The document's two ways in over one stack: its reference, and the path the first gave.
struct served
{
    served(const include_tree::tree &held, const row &each, bool zipped)
            : stack()
            , shown((held.root() / "robot.zip").generic_string() + "!/arm/urdf/arm.xacro")
    {
        for(const entry &one : archive_of(each))
            held.write("ws/" + one.name, one.bytes);
        if(zipped)
            stack.source(zip_source_fixture::opened(held, archive_of(each), stack.log()));
        else
            stack.directory(held.root() / "ws");
        if(each.shadowed)
            stack.directory(held.root() / "ws");
    }

    std::filesystem::path path()
    {
        return stack.sources().layers().front().path_of("arm", "urdf/arm.xacro").value();
    }

    layered stack;
    std::string shown;
};

void reported(const std::vector<meios::captured_diagnostic> &records, const row &each, const std::string &shown)
{
    zip_source_sweep::clean("returned record", records);
    const auto found = std::ranges::find_if(records, [&each](const meios::captured_diagnostic &one) { return one.message.find(each.holds) != std::string::npos; });
    REQUIRE(found != records.end());
    INFO(found->message);
    CHECK(found->loc.file.generic_string() == (each.at == place::nowhere ? "" : shown));
    CHECK((found->loc.line > 0) == (each.at == place::in_document));
}

template<typename Document>
void loads(served &from, const Document &document, const row &each)
{
    const asset_places_fixture::attempt made = from.stack.load(document, lenient());
    zip_source_sweep::clean(made);
    REQUIRE(made.loaded.has_value());
    const meios::load_result &loaded = *made.loaded;
    if(each.at != place::nowhere)
        reported(loaded.diagnostics, each, from.shown);
    for(const record_locations::named_location &one : record_locations::located(loaded.robot))
        CHECK(one.at.file.generic_string() == from.shown);
}

template<typename Document>
void loads_into(served &from, const Document &document, const row &each)
{
    record_locations::gathering_sink sink;
    const meios::load_summary summary = meios::load_urdf_into(document, lenient(), from.stack.sources(), sink, from.stack.log());
    REQUIRE(has(summary.claims, meios::completeness::parsed));
    reported(summary.diagnostics, each, from.shown);
    zip_source_sweep::clean("handed over", sink.kept);
    CHECK_FALSE(record_locations::located(sink.kept).empty());
}

}

TEST_CASE("a load from a zip that succeeds returns no scratch path, for records logged without a location too", "[io][zip][display]")
{
    std::vector<row> all = rows();
    all.push_back(undelivered_part);
    for(const row &each : all)
    {
        CAPTURE(each.holds);
        const include_tree::tree held;
        served zip(held, each, true);
        const meios::served_reference reference{"arm", "urdf/arm.xacro"};
        loads(zip, reference, each);
        loads(zip, zip.path(), each);
        loads_into(zip, reference, each);
        loads_into(zip, zip.path(), each);
    }
}

TEST_CASE("the same loads from the directory return the same records at the directory's paths", "[io][zip][display]")
{
    using zip_source_sweep::told;
    const meios::served_reference reference{"arm", "urdf/arm.xacro"};
    for(const row &each : rows())
    {
        CAPTURE(each.holds);
        const include_tree::tree held;
        served zip(held, each, true);
        served plain(held, each, false);
        const asset_places_fixture::attempt zipped = zip.stack.load(reference, lenient());
        const asset_places_fixture::attempt beside = plain.stack.load(reference, lenient());
        REQUIRE(zipped.loaded.has_value());
        REQUIRE(beside.loaded.has_value());
        const std::vector<std::string> shown{(held.root() / "robot.zip").generic_string() + "!/"};
        CHECK(told(zipped.loaded->diagnostics, shown) == told(beside.loaded->diagnostics, zip_source_sweep::spellings(held.root() / "ws")));
        CHECK(zipped.loaded->claims == beside.loaded->claims);
        CHECK(std::ranges::all_of(beside.loaded->diagnostics,
                                  [&held](const meios::captured_diagnostic &one) { return std::filesystem::equivalent(one.loc.file, held.root() / "ws/arm/urdf/arm.xacro"); }));
    }
}
