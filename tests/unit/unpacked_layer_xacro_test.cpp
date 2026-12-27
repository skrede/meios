#include "xacro_include_tree.h"
#include "unpacked_layer_fixture.h"
#include "load_asset_places_fixture.h"
#include "load_served_document_fixture.h"

#include <meios/urdf.h>

#include <meios/io/served_reference.h>

#include <meios/diagnostic/diagnostic_code.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <algorithm>
#include <string_view>

using unpacked_layer_fixture::entry;
using unpacked_layer_fixture::layer;
using unpacked_layer_fixture::shelf;
using asset_places_fixture::attempt;
using served_document_fixture::layered;

namespace
{

const std::vector<entry> parts{{"p/urdf/leaf.xacro", include_tree::binds("listed"), shelf::listed},
                               {"p/urdf/hidden.xacro", include_tree::binds("hidden"), shelf::hidden},
                               {"p/urdf/torn.xacro", include_tree::binds("torn"), shelf::listed},
                               {"p/urdf/leaf.yaml", "name: listed\n", shelf::listed},
                               {"p/urdf/hidden.yaml", "name: hidden\n", shelf::hidden},
                               {"p/urdf/torn.yaml", "name: torn\n", shelf::listed},
                               {"t/urdf/leaf.xacro", include_tree::binds("t"), shelf::listed}};

std::string including(const std::string &filename)
{
    return include_tree::include(filename) + "<link name=\"${leaf}\"/>";
}

std::string if_there(const std::string &filename)
{
    return "<xacro:property name=\"leaf\" value=\"skipped\"/><xacro:include filename=\"" + filename + "\" optional=\"true\"/><link name=\"${leaf}\"/>";
}

const std::vector<std::string> ways{"$(find p)/urdf/", "", "../urdf/", "package://p/urdf/"};

std::vector<std::string> required_reads(const std::string &stem)
{
    std::vector<std::string> bodies;
    for(const std::string &way : ways)
    {
        bodies.push_back(including(way + stem + ".xacro"));
#ifdef MEIOS_HAS_YAML
        bodies.push_back("<link name=\"${xacro.load_yaml('" + way + stem + ".yaml')['name']}\"/>");
#endif
    }
    return bodies;
}

attempt load_part(const include_tree::tree &held, const std::string &body, const std::vector<std::string> &torn = {})
{
    std::vector<entry> entries = parts;
    entries.push_back({"p/urdf/robot.xacro", include_tree::robot(body), shelf::listed});
    layered stack;
    stack.source(layer(held, entries, torn));
    return stack.load(meios::served_reference{"p", "urdf/robot.xacro"});
}

bool loads_link(const attempt &made, std::string_view name)
{
    return made.loaded.has_value() && made.loaded->robot.links.size() == 1 && made.loaded->robot.links.front().name == name;
}

bool says(const attempt &made, std::string_view text)
{
    return std::ranges::any_of(made.records, [text](const asset_places_fixture::noted &record) { return record.message.find(text) != std::string::npos; });
}

void refuses_in_words(const std::string &body, const std::vector<std::string> &torn)
{
    CAPTURE(body);
    const include_tree::tree held;
    const attempt made = load_part(held, body, torn);
    CHECK_FALSE(made.loaded.has_value());
    CHECK(says(made, "the crate is torn"));
}

}

TEST_CASE("an include or a YAML file below an unpacked package is read where the index holds it", "[urdf][load][include][source]")
{
    for(const std::string &body : required_reads("leaf"))
    {
        CAPTURE(body);
        const include_tree::tree held;
        CHECK(loads_link(load_part(held, body), "listed"));
    }
}

TEST_CASE("an include or a YAML file only the disk below an unpacked package holds is missing", "[urdf][load][include][source]")
{
    for(const std::string &body : required_reads("hidden"))
    {
        CAPTURE(body);
        const include_tree::tree held;
        const attempt made = load_part(held, body);
        CHECK_FALSE(made.loaded.has_value());
        CHECK_FALSE(says(made, "leads out of"));
    }
}

TEST_CASE("a file its layer could not unpack refuses an include and a YAML read in the layer's words", "[urdf][load][include][source]")
{
    for(const std::string &body : required_reads("torn"))
        refuses_in_words(body, {"p/urdf/torn.xacro", "p/urdf/torn.yaml"});
}

TEST_CASE("an optional include skips a file the index does not hold and refuses one that could not be unpacked", "[urdf][load][include][source]")
{
    for(const std::string &way : {ways[0], ways[1], ways[2]})
        for(const std::string stem : {"hidden", "missing"})
        {
            CAPTURE(way, stem);
            const include_tree::tree held;
            CHECK(loads_link(load_part(held, if_there(way + stem + ".xacro")), "skipped"));
        }
    for(const std::string &way : ways)
        refuses_in_words(if_there(way + "torn.xacro"), {"p/urdf/torn.xacro"});
}

TEST_CASE("a whole package that could not be unpacked refuses through another, by a pattern too", "[urdf][load][include][source]")
{
    for(const std::string way : {"$(find p)/../t/urdf/", "../../t/urdf/"})
        for(const std::string name : {"leaf.xacro", "missing.xacro", "*.xacro"})
        {
            refuses_in_words(including(way + name), {"t"});
            refuses_in_words(if_there(way + name), {"t"});
        }
}
