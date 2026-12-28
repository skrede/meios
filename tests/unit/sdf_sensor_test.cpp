#include "sdf_tree.h"
#include "sdf_fixture.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

using meios::diagnostic_code;

namespace
{

const std::string noise = "<imu><angular_velocity><x><noise type='gaussian'>\n<stddev>0.009</stddev></noise></x></angular_velocity></imu>";

// The sensor stands on line 2.
std::string sensed(const std::string &body, const std::string &attributes = "name='imu0' type='imu'")
{
    return in_link("\n  <sensor " + attributes + ">" + body + "</sensor>");
}

sdf_reading read_dropping(const std::string &text)
{
    sdf_setup setup;
    setup.plugins = meios::plugin_policy::drop;
    return read_sdf(text, setup);
}

}

TEST_CASE("an inertial sensor arrives as a tree of what the document says and nothing else", "[sdf][sensor]")
{
    const sdf_reading out = read_sdf(sensed("<always_on>1</always_on><update_rate> 200 </update_rate><pose relative_to='base' degrees='true'>0 0 0.1 0 0 90</pose>" + noise));
    CHECK(out.records.empty());
    CHECK(out.claims == meios::all_claims);
    REQUIRE(placed(out) == std::vector<std::string>{"sensor @ link:base:0:"});
    CHECK(out.sink.extensions.front().kind == meios::extension_kind::element);
    CHECK(written(out.sink.extensions.front()) ==
          "sensor name='imu0' type='imu' (always_on \"1\") (update_rate \"200\") (pose relative_to='base' degrees='true' \"0 0 0.1 0 0 90\")"
          " (imu (angular_velocity (x (noise type='gaussian' (stddev \"0.009\")))))");
}

TEST_CASE("no text in a sensor is read as a number or a truth value", "[sdf][sensor]")
{
    const sdf_reading out = read_sdf(sensed("<always_on>perhaps</always_on><update_rate>1e999 Hz</update_rate><pose>x</pose>"));
    CHECK(out.records.empty());
    REQUIRE(out.sink.extensions.size() == 1);
    CHECK(written(out.sink.extensions.front()) == "sensor name='imu0' type='imu' (always_on \"perhaps\") (update_rate \"1e999 Hz\") (pose \"x\")");
}

TEST_CASE("every part of a sensor is placed where the document has it", "[sdf][sensor]")
{
    const std::string text = sensed(noise);
    const sdf_reading out  = read_sdf(text);
    REQUIRE(out.sink.extensions.size() == 1);
    const meios::extension &sensor = out.sink.extensions.front();
    CHECK(sensor.loc.file == "inline.sdf");
    CHECK(sensor.loc.line == 2);
    CHECK(spot(sensor.loc) == spot(text, "sensor "));
    REQUIRE(sensor.attributes.size() == 2);
    CHECK(spot(sensor.attributes[1].loc) == spot(text, "imu'>"));
    const auto stddev = node_at(sensor, "imu/angular_velocity/x/noise/stddev");
    REQUIRE(stddev);
    CHECK(stddev->text == "0.009");
    CHECK(stddev->loc.line == 3);
    CHECK(spot(stddev->loc) == spot(text, "stddev>0.009"));
}

TEST_CASE("sensors of every type arrive alike and in document order", "[sdf][sensor]")
{
    const std::string types[] = {"imu", "camera", "gpu_lidar", "sonic"};
    std::string body;
    std::vector<std::string> expected;
    for(const std::string &type : types)
    {
        body += "<sensor name='" + type + "0' type='" + type + "'><update_rate>5</update_rate></sensor>";
        expected.push_back("sensor name='" + type + "0' type='" + type + "' (update_rate \"5\")");
    }
    const sdf_reading out = read_sdf(in_link(body));
    CHECK(out.records.empty());
    std::vector<std::string> arrived;
    for(const meios::extension &item : out.sink.extensions)
        arrived.push_back(written(item));
    CHECK(arrived == expected);
}

TEST_CASE("a name no sensor has is named once and stays in the tree", "[sdf][sensor]")
{
    const sdf_reading out = read_sdf(sensed("<imu><nois typ='x'>1</nois></imu>", "name='imu0' type='imu' typ='x'"));
    CHECK(out.records.size() == 2);
    CHECK(coded(out, diagnostic_code::unknown_attribute, "'typ' on <sensor name='imu0'> is delivered as written") == 1);
    CHECK(coded(out, diagnostic_code::unknown_element, "<nois> under <imu> is delivered as written") == 1);
    REQUIRE(out.sink.extensions.size() == 1);
    CHECK(written(out.sink.extensions.front()) == "sensor name='imu0' type='imu' typ='x' (imu (nois typ='x' \"1\"))");
}

TEST_CASE("an include in content that is not read is delivered and not followed", "[sdf][sensor]")
{
    const std::string include = "<include><uri>model://hand</uri></include>";
    for(const std::string &text : {sensed(include), in_link("<velocity_decay>" + include + "</velocity_decay>")})
    {
        CAPTURE(text);
        const sdf_reading out = read_sdf(text);
        CHECK(out.errors == 0);
        CHECK(coded(out, diagnostic_code::unknown_element, "<include>") == 1);
        REQUIRE(out.sink.extensions.size() == 1);
        CHECK(written(out.sink.extensions.front()).find("(include (uri \"model://hand\"))") != std::string::npos);
    }
    const sdf_reading foreign = read_sdf(in_link("<sim:tag>" + include + "</sim:tag>"));
    CHECK(foreign.records.empty());
    CHECK(foreign.sink.extensions.size() == 1);
}

TEST_CASE("a default namespace on a sensor names nothing in its tree", "[sdf][sensor]")
{
    const std::string text = sensed("<imu xmlns='urn:x'/><sim:tag xmlns='urn:y' a='1'><c/></sim:tag><topic>t</topic>", "xmlns='urn:x' name='imu0' type='imu'");
    const sdf_reading out  = read_sdf(text);
    CHECK(out.records.size() == 2);
    CHECK(coded(out, diagnostic_code::extension_ignored) == 2);
    REQUIRE(out.sink.extensions.size() == 1);
    const meios::extension &sensor = out.sink.extensions.front();
    CHECK(written(sensor) == "sensor name='imu0' type='imu' (imu) ({urn:sim}tag a='1' ({urn:y}c)) (topic \"t\")");
    CHECK(spot(sensor.attributes[0].loc) == spot(text, "imu0'"));
    CHECK(spot(node_at(sensor, "topic")->loc) == spot(text, "topic>t"));
}

TEST_CASE("a dropped plugin is gone from the tree of a sensor and the rest arrives", "[sdf][sensor]")
{
    const std::string plugin = "<plugin name='drive' filename='libdrive.so'>\n<gain>2</gain></plugin>";
    for(const std::string &body : {plugin + "<imu/><topic>t</topic>", "<imu>" + plugin + "</imu><topic>t</topic>"})
    {
        CAPTURE(body);
        const std::string text = sensed(body);
        const sdf_reading out  = read_dropping(text);
        CHECK(out.records.size() == 1);
        CHECK(coded(out, diagnostic_code::plugin_dropped) == 1);
        REQUIRE(out.sink.extensions.size() == 1);
        CHECK(written(out.sink.extensions.front()) == "sensor name='imu0' type='imu' (imu) (topic \"t\")");
        CHECK(spot(node_at(out.sink.extensions.front(), "topic")->loc) == spot(text, "topic>t"));
    }
}
