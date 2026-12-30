#include "load_yaml_probe.h"
#include "load_beside_root_fixture.h"

#include <meios/diagnostic/diagnostic_code.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <utility>
#include <filesystem>
#include <string_view>

using load_yaml::evaluate;
using load_yaml::names;
using load_yaml::reading;

TEST_CASE("a bare load_yaml reads the document the prefixed call reads", "[native][yaml][load_yaml]")
{
    CHECK(evaluate("load_yaml('catalogue.yaml')['name']").rendered == "parts");
    CHECK(evaluate("load_yaml(catalogue_file)['name']").rendered == "parts");

    const reading got = evaluate("load_yaml('cfg/' + stem + '.yaml')['arm']['length']");
    CHECK_FALSE(got.failed);
    CHECK(got.rendered == "0.12");
    CHECK(got.loads == std::vector<std::string>{ "cfg/arm.yaml" });
}

TEST_CASE("a bare load_yaml of an unreachable name refuses as an unresolved asset", "[native][yaml][load_yaml]")
{
    const reading got = evaluate("load_yaml('absent.yaml')");

    CHECK(got.failed);
    CHECK(names(got, "cannot reach the auxiliary document \"absent.yaml\""));
    CHECK(got.codes == std::vector<meios::diagnostic_code>{ meios::diagnostic_code::unresolved_asset });
}

TEST_CASE("a bare load_yaml of an argument that is not text refuses naming its kind", "[native][yaml][load_yaml]")
{
    const std::pair<std::string_view, std::string_view> rows[] = {{"load_yaml(1)", "an integer"},
                                                                  {"load_yaml(1.5)", "a real"},
                                                                  {"load_yaml(True)", "a boolean"}};

    for(const std::pair<std::string_view, std::string_view> &row : rows)
    {
        INFO(row.first);
        const reading got = evaluate(row.first);
        CHECK(got.failed);
        CHECK(names(got, std::string("named by text, not by ") + std::string(row.second)));
        CHECK(got.loads.empty());
    }
}

TEST_CASE("a bare load_yaml takes exactly one argument", "[native][yaml][load_yaml]")
{
    // The syntax walk ahead of evaluation refuses the unclosed call before the helper reads its argument.
    CHECK(names(evaluate("load_yaml('catalogue.yaml'"), "expected ')' after arguments"));
    CHECK(names(evaluate("load_yaml('catalogue.yaml', 'arm.yaml')"), "load_yaml takes one argument"));
}

#ifdef MEIOS_TEST_HAS_YAML

namespace
{

using beside_root_fixture::load_outcome;

std::filesystem::path reading_link(const include_tree::tree &held, std::string_view expression)
{
    held.write("doc/v.yaml", "v: 3\n");
    held.write("out.yaml", "v: 4\n");
    return held.write("doc/robot.xacro", include_tree::robot("<link name=\"l${" + std::string(expression) + "}\"/>"));
}

}

TEST_CASE("a bare load_yaml reads a document beside the description by key or by member", "[native][yaml][load_yaml]")
{
    for(std::string_view expression : {"load_yaml('v.yaml').v", "load_yaml('v.yaml')['v']"})
    {
        INFO(expression);
        const include_tree::tree held;
        CHECK(beside_root_fixture::loads_link(meios::load_urdf(reading_link(held, expression)), "l3"));
    }
}

TEST_CASE("a bare load_yaml of a document outside every admitted directory refuses as the prefixed call does", "[native][yaml][load_yaml]")
{
    for(std::string_view expression : {"load_yaml('../out.yaml').v", "xacro.load_yaml('../out.yaml').v"})
    {
        INFO(expression);
        const include_tree::tree held;
        const load_outcome loaded = meios::load_urdf(reading_link(held, expression));
        REQUIRE_FALSE(loaded.has_value());
        CHECK(loaded.error().code == meios::diagnostic_code::uncontained_asset);
    }
}

// As with abs_filename, a property of the name is read where the name is read, and a call still reaches the helper.
TEST_CASE("a property named load_yaml reads as the property while a call of the name still loads", "[native][yaml][load_yaml]")
{
    const include_tree::tree held;
    const std::string shadow = "<xacro:property name=\"load_yaml\" value=\"5\"/>";
    held.write("doc/v.yaml", "v: 3\n");

    const std::filesystem::path read = held.write("doc/read.xacro", include_tree::robot(shadow + "<link name=\"l${load_yaml + 1}\"/>"));
    const std::filesystem::path call = held.write("doc/call.xacro", include_tree::robot(shadow + "<link name=\"l${load_yaml('v.yaml').v}\"/>"));
    CHECK(beside_root_fixture::loads_link(meios::load_urdf(read), "l6"));
    CHECK(beside_root_fixture::loads_link(meios::load_urdf(call), "l3"));
}

#endif
