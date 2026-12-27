#include "zip_source_sweep.h"
#include "xacro_include_tree.h"
#include "zip_source_fixture.h"
#include "load_asset_places_fixture.h"
#include "zip_source_flatten_fixture.h"
#include "load_served_document_fixture.h"

#include <meios/urdf.h>
#include <meios/bundle.h>

#include <meios/io/served_reference.h>

#include <meios/diagnostic/diagnostic_code.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

using zip_flatten_fixture::holds;
using zip_flatten_fixture::written;
using zip_flatten_fixture::packages;
using zip_source_fixture::entry;

namespace
{

struct row
{
    std::string content;
    std::string expected;
    std::string holder;
};

const std::vector<row> rows{{"<gazebo><plugin name=\"p\" filename=\"lib.so\"><parameters>$(find arm)/config/c.yaml</parameters></plugin></gazebo>",
                             "<parameters>package://arm/config/c.yaml</parameters>", "<parameters>"},
                            {"<gazebo><sim path=\"file://$(find arm)/media\"/></gazebo>", "path=\"package://arm/media\"", "'path'"},
                            {"<gazebo reference=\"a\"><paths>--from $(find arm)/a.yaml $(find arm)/../hand/b.yaml --to x\\y</paths></gazebo>",
                             ">--from package://arm/a.yaml package://hand/b.yaml --to x\\y</paths>", "<paths>"},
                            {"<gazebo><one kept=\"/opt/x\"><two><three>[$(find arm)]</three></two></one></gazebo>", "<one kept=\"/opt/x\">", "<three>"}};

std::vector<entry> archive_of(const std::string &link_attribute, const std::string &content)
{
    const std::string open = "<robot name=\"r\" xmlns:xacro=\"http://www.ros.org/wiki/xacro\" xmlns:sim=\"urn:sim\">";
    return {{"arm/urdf/arm.xacro", open + "<link name=\"a\"" + link_attribute + "/>" + content + "</robot>"}, {"arm/config/c.yaml", "a: 1"}, {"hand/b.yaml", "b: 1"}};
}

const std::string every_row = rows[0].content + rows[1].content + rows[2].content + rows[3].content;
const std::string marked    = " sim:mark=\"$(find arm)/mark.txt\"";

}

TEST_CASE("extension content holding a path of a zip's package names it by package in every document", "[io][zip][flatten][extension]")
{
    packages zip(archive_of(marked, every_row), true);
    const meios::model<> robot = zip.load().robot;
    std::vector<written> texts = zip_flatten_fixture::bundled(robot, zip);
    texts.push_back(zip_flatten_fixture::flattened(robot, zip.stack.sources()));
    for(const written &out : texts)
    {
        CHECK(out.status == meios::emit_status::ok);
        CHECK(out.records.empty());
        zip_source_sweep::clean("written", out.text);
        CHECK(holds(out.text, "mark=\"package://arm/mark.txt\""));
        CHECK(holds(out.text, "<three>[package://arm]</three>"));
        for(const row &each : rows)
            CHECK(holds(out.text, each.expected));
    }
}

TEST_CASE("extension content holding a path of a zip's package is refused where no sources are given", "[io][zip][flatten][extension]")
{
    for(const row &each : rows)
    {
        CAPTURE(each.content);
        packages zip(archive_of("", each.content), true);
        zip_flatten_fixture::refused(zip_flatten_fixture::flattened_alone(zip.load().robot), each.holder);
    }
    packages zip(archive_of(marked, ""), true);
    zip_flatten_fixture::refused(zip_flatten_fixture::flattened_alone(zip.load().robot), "mark");
}

TEST_CASE("extension content is written alike with sources and without them where no layer unpacks", "[io][zip][flatten][extension]")
{
    packages plain(archive_of(marked, every_row), false);
    const meios::model<> robot = plain.load().robot;
    REQUIRE(robot.extensions.size() == rows.size() + 1);
    const written alone = zip_flatten_fixture::flattened_alone(robot);
    const written given = zip_flatten_fixture::flattened(robot, plain.stack.sources());
    CHECK(alone.status == meios::emit_status::ok);
    CHECK(given.text == alone.text);
    CHECK(holds(given.text, "ws/arm/config/c.yaml</parameters>"));
    CHECK(alone.records.empty());
    CHECK(given.records.empty());
}

TEST_CASE("a warning says where another source answers a package reference written into an extension", "[io][zip][flatten][extension]")
{
    const include_tree::tree held;
    served_document_fixture::layered stack;
    stack.memory({{"arm", "config/c.yaml", "above"}}).source(zip_source_fixture::opened(held, archive_of("", rows[0].content), stack.log()));
    const asset_places_fixture::attempt made = stack.load(meios::served_reference{"arm", "urdf/arm.xacro"});
    REQUIRE(made.loaded.has_value());

    const written out = zip_flatten_fixture::flattened(made.loaded->robot, stack.sources());
    CHECK(out.status == meios::emit_status::ok);
    REQUIRE(out.records.size() == 1);
    CHECK(out.records.front().code == meios::diagnostic_code::ambiguous_asset_base);
    CHECK(out.records.front().loc.line == 1);
    CHECK(holds(out.records.front().message, "'package://arm/config/c.yaml'"));
}
