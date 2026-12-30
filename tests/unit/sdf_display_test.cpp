#include "sdf_fixture.h"
#include "xacro_include_tree.h"
#include "unpacked_layer_fixture.h"

#include <catch2/catch_test_macros.hpp>

using unpacked_layer_fixture::shelf;

namespace
{

// The fixture's tree shows `crate!/` and the path below it.
sdf_reading read_unpacked(std::string_view text)
{
    const include_tree::tree held;
    meios::source_stack sources{unpacked_layer_fixture::layer(held, {{"arm/arm.sdf", "", shelf::listed}})};
    sdf_setup setup;
    setup.document = unpacked_layer_fixture::unpacked_root(held) / "arm" / "arm.sdf";
    setup.sources  = sources;
    return read_sdf(text, setup);
}

}

TEST_CASE("a refusal in an unpacked document names the entry", "[sdf][unpacked]")
{
    for(const std::string &text : {std::string("<sdf version=\"1.7\"/>"), std::string("<sdf"), in_sdf("")})
    {
        const sdf_reading out = read_unpacked(text);
        CHECK(out.sink.calls.empty());
        REQUIRE(out.records.size() == 1);
        CHECK(out.records.front().loc.file.generic_string() == "crate!/arm/arm.sdf");
    }
}

TEST_CASE("the frames and floating roots of an unpacked document and their poses are located in the entry", "[sdf][unpacked]")
{
    const sdf_reading out = read_unpacked(in_model("<pose>0 0 1 0 0 0</pose><link name=\"base\"><pose>1 0 0 0 0 0</pose></link>"));
    CHECK(out.records.empty());
    REQUIRE(out.sink.frames.size() == 2);
    for(const meios::frame<double> &one : out.sink.frames)
    {
        CHECK(one.origin_loc.value().file.generic_string() == "crate!/arm/arm.sdf");
        CHECK(one.authored.value().loc.file.generic_string() == "crate!/arm/arm.sdf");
    }
    REQUIRE(out.sink.floating_roots.size() == 1);
    CHECK(out.sink.floating_roots.front().origin_loc.value().file.generic_string() == "crate!/arm/arm.sdf");
    CHECK(out.sink.floating_roots.front().authored.value().loc.file.generic_string() == "crate!/arm/arm.sdf");
}

TEST_CASE("a link of an unpacked document is located in the entry", "[sdf][unpacked]")
{
    const sdf_reading out = read_unpacked(in_link(""));
    CHECK(out.records.empty());
    REQUIRE(out.sink.links.size() == 1);
    REQUIRE(out.sink.links.front().origin_loc);
    CHECK(out.sink.links.front().origin_loc->file.generic_string() == "crate!/arm/arm.sdf");
}
