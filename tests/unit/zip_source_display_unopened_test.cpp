#include "record_locations.h"
#include "load_asset_places_fixture.h"
#include "load_served_document_fixture.h"

#include <meios/urdf.h>
#include <meios/xacro.h>

#include <meios/source_zip/zip_errc.h>
#include <meios/source_zip/zip_input.h>
#include <meios/source_zip/zip_layout.h>
#include <meios/source_zip/zip_source.h>

#include <meios/diagnostic/level.h>
#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/missing_asset.h>
#include <meios/diagnostic/diagnostic_code.h>
#include <meios/diagnostic/topology_policy.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstdint>

using asset_places_fixture::noted;
using served_document_fixture::layered;

TEST_CASE("a parser a caller drives names an archive that did not open, the first time as every time", "[io][zip][display]")
{
    layered stack;
    stack.source(meios::zip_source{meios::zip_input::bytes("no archive", "robot.zip"), meios::zip_layout::by_folder(), stack.log()});
    std::vector<noted> records;
    meios::log_sink_f<asset_places_fixture::recorder> log{asset_places_fixture::recorder{records}};
    meios::core_evaluator eval;
    for(std::int32_t round = 0; round < 2; ++round)
    {
        CAPTURE(round);
        records.clear();
        meios::parse_context context{stack.sources(),         eval,    log, meios::missing_asset::warn, meios::topology_policy::warn, meios::material_policy::warn,
                                     meios::strictness::warn, "a.urdf"};
        record_locations::gathering_sink sink;
        meios::basic_parser<meios::urdf_reader>(context).parse(served_document_fixture::writing("package://arm/meshes/link.stl"), sink);
        CHECK(sink.kept.links.size() == 1);
        REQUIRE(records.size() == 1);
        INFO(records.front().message);
        CHECK(records.front().message.find("'robot.zip'") != std::string::npos);
        CHECK(records.front().loc.file == "a.urdf");
        REQUIRE(records.front().cause.has_value());
        CHECK(records.front().cause->native == meios::zip_errc::refused_archive);
    }
}
