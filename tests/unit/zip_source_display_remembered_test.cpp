#include "zip_source_sweep.h"
#include "xacro_include_tree.h"
#include "zip_source_fixture.h"
#include "load_asset_places_fixture.h"
#include "load_served_document_fixture.h"

#include <meios/urdf.h>

#include <meios/source_zip/zip_input.h>
#include <meios/source_zip/zip_layout.h>
#include <meios/source_zip/zip_source.h>

#include <meios/io/served_reference.h>

#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/diagnostic_code.h>
#include <meios/diagnostic/operation_failure.h>
#include <meios/diagnostic/captured_diagnostic.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstdint>
#include <utility>
#include <optional>
#include <algorithm>

using include_tree::robot;
using include_tree::include;
using zip_source_fixture::entry;
using zip_source_fixture::flipped;
using zip_source_fixture::archived;
using asset_origin_fixture::mesh;
using asset_origin_fixture::link_of;
using asset_places_fixture::attempt;
using served_document_fixture::layered;

namespace
{

const std::string torn = "hand/meshes/palm.stl";

const std::vector<std::string> finds{link_of("a", mesh("$(find hand)/meshes/palm.stl")),
                                     "<xacro:property name=\"hand\" value=\"$(find hand)\"/>" + link_of("a", mesh("${hand}/meshes/palm.stl"))};

meios::zip_source by_bytes(const std::string &archive, const std::string &name, meios::log_sink &log)
{
    return {meios::zip_input::bytes(archive, name), meios::zip_layout::by_folder(), log};
}

std::string archive_of(const std::string &body, const std::string &damaged)
{
    return flipped(archived({{"arm/urdf/arm.xacro", robot('\n' + body)}, {"arm/meshes/link.stl", "solid"}, {torn, "palm mesh"}}), damaged);
}

bool unpacking(const std::optional<meios::operation_failure> &cause)
{
    return cause && cause->operation == meios::operation_kind::unpack;
}

// Every record of a failed unpacking, and the returned error, names what is at fault.
void blames(const attempt &made, const std::string &shown)
{
    zip_source_sweep::clean(made);
    REQUIRE_FALSE(made.loaded.has_value());
    const meios::load_error &error = made.loaded.error();
    INFO("returned: " << error.message);
    CHECK((!unpacking(error.cause) || error.message.find('\'' + shown + '\'') != std::string::npos));
    bool told = unpacking(error.cause);
    for(const asset_places_fixture::noted &each : made.records)
        if(unpacking(each.cause))
        {
            INFO("heard: " << each.message);
            CHECK(each.message.find('\'' + shown + '\'') != std::string::npos);
            told = true;
        }
    CHECK(told);
}

// Of the two entries, each record names the one of the mesh it is about, whether heard or returned.
void names_apart(layered &stack, const std::string &hand, const std::string &foot)
{
    meios::urdf_load_options opts;
    opts.strict        = meios::strictness::warn;
    opts.on_missing    = meios::missing_asset::warn;
    const attempt made = stack.load(meios::served_reference{"arm", "urdf/arm.xacro"}, opts);
    REQUIRE_FALSE(made.loaded.has_value());
    std::vector<std::string> messages{made.loaded.error().message};
    for(const meios::captured_diagnostic &each : made.loaded.error().diagnostics)
        messages.push_back(each.message);
    for(const asset_places_fixture::noted &each : made.records)
        messages.push_back(each.message);
    const auto holding = [](std::string text) { return [text = std::move(text)](const std::string &message) { return message.find(text) != std::string::npos; }; };
    for(const std::string &message : messages)
    {
        INFO(message);
        CHECK(holding(hand)(message) != holding(foot)(message));
        CHECK_FALSE((holding("'package://hand/palm.stl'")(message) && holding(foot)(message)));
        CHECK_FALSE((holding("'../../foot/sole.stl'")(message) && holding(hand)(message)));
    }
    CHECK(std::ranges::any_of(messages, holding(foot)));
}

std::vector<std::string> roads()
{
    std::vector<std::string> bodies{include("$(find arm)/../hand/part.xacro"),
                                    include("../../hand/part.xacro"),
                                    include("../../hand/*.xacro"),
                                    link_of("a", mesh("$(find arm)/../hand/meshes/palm.stl")),
                                    link_of("a", mesh("../../hand/meshes/palm.stl")),
                                    link_of("a", mesh("package://hand/meshes/palm.stl")),
                                    include("package://hand/part.xacro")};
    bodies.insert(bodies.end(), finds.begin(), finds.end());
#ifdef MEIOS_HAS_YAML
    bodies.push_back("<link name=\"${xacro.load_yaml('../../hand/name.yaml')['name']}\"/>");
    bodies.push_back("<link name=\"${xacro.load_yaml('package://hand/name.yaml')['name']}\"/>");
#endif
    return bodies;
}

}

TEST_CASE("a damaged package is named on every road into it, by the load that meets it first and by the next", "[io][zip][display]")
{
    const meios::served_reference document{"arm", "urdf/arm.xacro"};
    for(const std::string &body : roads())
    {
        CAPTURE(body);
        layered stack;
        stack.source(by_bytes(archive_of(body, torn), "robot.zip", stack.log()));
        blames(stack.load(document), "robot.zip!/" + torn);
        blames(stack.load(document), "robot.zip!/" + torn);
    }
}

TEST_CASE("a find of a damaged package says why and names the entry, also where the source reports to another log", "[io][zip][display]")
{
    meios::log_sink elsewhere;
    for(const std::string &body : finds)
    {
        CAPTURE(body);
        layered stack;
        stack.source(by_bytes(archive_of(body, torn), "robot.zip", elsewhere));
        const attempt made = stack.load(meios::served_reference{"arm", "urdf/arm.xacro"});
        blames(made, "robot.zip!/" + torn);
        CHECK(unpacking(made.loaded.error().cause));
        CHECK(made.loaded.error().code == meios::diagnostic_code::unresolved_find);
    }
}

TEST_CASE("a load of a document from a package remembered as damaged names the entry", "[io][zip][display]")
{
    layered stack;
    stack.source(by_bytes(archive_of("<link name=\"a\"/>", "arm/meshes/link.stl"), "robot.zip", stack.log()));
    for(std::int32_t round = 0; round < 2; ++round)
        blames(stack.load(meios::served_reference{"arm", "urdf/arm.xacro"}), "robot.zip!/arm/meshes/link.stl");
}

TEST_CASE("a load over an archive refused at construction names the archive", "[io][zip][display]")
{
    const include_tree::tree held;
    layered stack;
    stack.source(by_bytes("no archive", "robot.zip", stack.log()));
    blames(stack.load(meios::served_reference{"arm", "urdf/arm.xacro"}), "robot.zip");
    blames(stack.load(held.write("a.urdf", robot(link_of("a", mesh("package://arm/meshes/link.stl"))))), "robot.zip");
}

TEST_CASE("a failure of one archive is not laid to another that failed before it", "[io][zip][display]")
{
    const include_tree::tree held;
    layered stack;
    stack.source(by_bytes(flipped(archived({{"hand/palm.stl", "palm"}}), "hand/palm.stl"), "upper.zip", stack.log()));
    stack.source(by_bytes(flipped(archived({{"foot/sole.stl", "sole"}}), "foot/sole.stl"), "lower.zip", stack.log()));
    const auto writing = [&held](const std::string &filename) { return held.write("a.urdf", robot(link_of("a", mesh(filename)))); };
    for(std::int32_t round = 0; round < 2; ++round)
    {
        blames(stack.load(writing("package://hand/palm.stl")), "upper.zip!/hand/palm.stl");
        blames(stack.load(writing("package://foot/sole.stl")), "lower.zip!/foot/sole.stl");
    }
}

TEST_CASE("a load that goes on past one damaged package names each failure's own entry", "[io][zip][display]")
{
    const std::string joined = R"(<joint name="j" type="fixed"><parent link="a"/><child link="b"/></joint>)";
    const std::string robots = robot(link_of("a", mesh("package://hand/palm.stl")) + link_of("b", mesh("../../foot/sole.stl")) + joined);
    const std::string hand   = flipped(archived({{"hand/palm.stl", "palm"}}), "hand/palm.stl");
    const std::string foot   = flipped(archived({{"arm/urdf/arm.xacro", robots}, {"foot/sole.stl", "sole"}}), "foot/sole.stl");
    const std::string both   = archived({{"arm/urdf/arm.xacro", robots}, {"hand/palm.stl", "palm"}, {"foot/sole.stl", "sole"}});
    layered one;
    one.source(by_bytes(flipped(flipped(both, "hand/palm.stl"), "foot/sole.stl"), "robot.zip", one.log()));
    layered two;
    two.source(by_bytes(hand, "upper.zip", two.log()));
    two.source(by_bytes(foot, "lower.zip", two.log()));
    for(std::int32_t round = 0; round < 2; ++round)
    {
        names_apart(one, "robot.zip!/hand/palm.stl", "robot.zip!/foot/sole.stl");
        names_apart(two, "upper.zip!/hand/palm.stl", "lower.zip!/foot/sole.stl");
    }
}
