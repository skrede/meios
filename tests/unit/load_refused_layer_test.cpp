#include "xacro_include_tree.h"
#include "load_asset_origin_fixture.h"
#include "load_asset_places_fixture.h"
#include "load_refused_layer_fixture.h"
#include "load_served_document_fixture.h"

#include <meios/urdf.h>

#include <meios/diagnostic/level.h>
#include <meios/diagnostic/missing_asset.h>
#include <meios/diagnostic/diagnostic_code.h>
#include <meios/diagnostic/operation_failure.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <algorithm>
#include <filesystem>
#include <string_view>

using asset_places_fixture::noted;
using asset_places_fixture::attempt;
using served_document_fixture::layered;
using refused_layer_fixture::failing_layer;

namespace
{

std::string mesh_named(std::string_view filename)
{
    return asset_origin_fixture::link_of("lower", asset_origin_fixture::mesh(filename));
}

std::string leaf_from(const std::string &include)
{
    return include + "<link name=\"${leaf}\"/>";
}

std::string optional_include(const std::string &filename)
{
    return "<xacro:property name=\"leaf\" value=\"skipped\"/><xacro:include filename=\"" + filename + "\" optional=\"true\"/><link name=\"${leaf}\"/>";
}

const std::vector<std::string> includes{leaf_from(include_tree::include("$(find pkg)/x.xacro")), leaf_from(include_tree::include("${'$(find pkg)' + '/x.xacro'}")),
                                        leaf_from(include_tree::include("package://pkg/x.xacro")), optional_include("$(find pkg)/x.xacro"), optional_include("package://pkg/x.xacro")};

const std::vector<std::string> references{
        mesh_named("package://pkg/meshes/a.stl"),
        mesh_named("$(find pkg)/meshes/a.stl"),
#ifdef MEIOS_HAS_YAML
        "<link name=\"${xacro.load_yaml('package://pkg/v.yaml')['name']}\"/>",
#endif
};

std::vector<std::string> every_road()
{
    std::vector<std::string> roads = includes;
    roads.insert(roads.end(), references.begin(), references.end());
    return roads;
}

// The lower layer holds the package complete, so a lookup that goes on finds every file.
attempt load_over_copy(const include_tree::tree &held, meios::operation_kind operation, bool holds, const std::string &body, const meios::urdf_load_options &opts = {})
{
    held.write("low/pkg/meshes/a.stl", "solid a\nendsolid a\n");
    held.write("low/pkg/x.xacro", include_tree::binds("lower"));
    held.write("low/pkg/v.yaml", "name: lower\n");
    layered stack;
    stack.source(failing_layer{operation, holds, stack.log()});
    stack.directory(held.root() / "low");
    return stack.load(held.write("doc/robot.xacro", include_tree::robot(body)), opts);
}

bool holds_text(const noted &record, std::string_view text)
{
    return record.message.find(text) != std::string::npos;
}

void refuses_in_words(const include_tree::tree &held, const attempt &made)
{
    for(const noted &record : made.records)
    {
        UNSCOPED_INFO(meios::to_string(record.code) << ": " << record.message);
        CHECK_FALSE(asset_places_fixture::names(record, held.root() / "low"));
        CHECK_FALSE(holds_text(record, "leads out of"));
        CHECK_FALSE(holds_text(record, "lies outside"));
    }
    CHECK_FALSE(made.loaded.has_value());
    const std::vector<noted>::const_iterator first = std::ranges::find(made.records, meios::level::error, &noted::level);
    REQUIRE(first != made.records.end());
    CHECK(holds_text(*first, "the crate is torn"));
}

bool words_the_cause(const noted &record, meios::diagnostic_code code)
{
    return record.code == code && record.cause && record.cause->operation == meios::operation_kind::unpack && holds_text(record, "pkg") && holds_text(record, "unpack") &&
            holds_text(record, "the crate is torn") && record.loc.line == 1;
}

}

TEST_CASE("a lookup ends at a refusal to contain or to unpack and at no other failure", "[operation_failure][source]")
{
    using enum meios::operation_kind;
    for(const meios::operation_kind operation : {contain, unpack})
        CHECK(meios::ends_lookup({operation, {}}));
    for(const meios::operation_kind operation : {status, canonicalize, open, read, close, create, permissions, write, publish})
        CHECK_FALSE(meios::ends_lookup({operation, {}}));
}

TEST_CASE("a layer that could not unpack a package ends the lookup on every road, whether or not it says it holds the package", "[urdf][load][source]")
{
    const include_tree::tree held;
    for(const bool holds : {false, true})
        for(const std::string &body : every_road())
        {
            CAPTURE(body, holds);
            refuses_in_words(held, load_over_copy(held, meios::operation_kind::unpack, holds, body));
        }
}

TEST_CASE("an include of a package its layer could not unpack is recorded at its line with the cause, optional or not", "[urdf][load][include][source]")
{
    const include_tree::tree held;
    for(const bool holds : {false, true})
        for(const std::string &body : includes)
        {
            CAPTURE(body, holds);
            const attempt made = load_over_copy(held, meios::operation_kind::unpack, holds, body);
            CHECK(std::ranges::any_of(made.records, [](const noted &record) { return words_the_cause(record, meios::diagnostic_code::unresolved_include); }));
        }
}

TEST_CASE("no missing-asset policy lets a mesh of a package its layer could not unpack through", "[urdf][load][mesh][source]")
{
    const include_tree::tree held;
    meios::urdf_load_options opts;
    for(const meios::missing_asset policy : {meios::missing_asset::skip, meios::missing_asset::warn})
        for(const std::string &body : {references[0], references[1]})
        {
            CAPTURE(body);
            opts.on_missing = policy;
            refuses_in_words(held, load_over_copy(held, meios::operation_kind::unpack, true, body, opts));
        }
}

TEST_CASE("a layer that could not read a package is passed over on every road", "[urdf][load][source]")
{
    const include_tree::tree held;
    for(const bool holds : {false, true})
        for(const std::string &body : every_road())
        {
            CAPTURE(body, holds);
            const attempt made = load_over_copy(held, meios::operation_kind::read, holds, body);
            REQUIRE(made.loaded.has_value());
            CHECK(made.loaded->robot.links.front().name == "lower");
            CHECK(std::ranges::none_of(made.records, [](const noted &record) { return record.level == meios::level::error; }));
        }
}

TEST_CASE("a mesh a layer could not read is warned about when the lower layer serves it", "[urdf][load][mesh][source]")
{
    const include_tree::tree held;
    const attempt made = load_over_copy(held, meios::operation_kind::read, false, references[0]);
    REQUIRE(asset_places_fixture::only(made, meios::level::warn, meios::diagnostic_code::unresolved_asset));
    CHECK(holds_text(made.records.front(), "passed over in layer 0"));
}

TEST_CASE("an include a layer refuses as uncontained keeps its own code and words", "[urdf][load][include][containment][source]")
{
    const include_tree::tree held;
    for(const std::string &body : includes)
    {
        CAPTURE(body);
        const attempt made = load_over_copy(held, meios::operation_kind::contain, false, body);
        REQUIRE_FALSE(made.loaded.has_value());
        CHECK(made.loaded.error().code == meios::diagnostic_code::uncontained_asset);
        CHECK(made.loaded.error().message.find("its source admits") != std::string::npos);
    }
}
