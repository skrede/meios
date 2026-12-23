#include "urdf_extension_probe.h"

#include <meios/diagnostic/claims.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <algorithm>
#include <string_view>

namespace
{

using anchors = std::vector<std::string>;

struct level_log final : meios::log_sink
{
    using meios::log_sink::log;

    void log(meios::level lvl, meios::diagnostic_code, const meios::source_location &, const std::string &) override
    {
        levels.push_back(lvl);
    }

    std::vector<meios::level> levels;
};

std::vector<meios::level> logged_levels(const std::string &text)
{
    level_log log;
    meios::source_stack sources;
    meios::core_evaluator eval;
    meios::parse_context context{sources, eval, log, meios::missing_asset::warn, meios::topology_policy::warn, meios::material_policy::warn, meios::strictness::fail, "inline.urdf"};
    meios::world_recorder recorder(log, meios::topology_policy::warn);
    meios::basic_parser<meios::urdf_reader>(context).parse(text, recorder);
    return log.levels;
}

std::string revolute(const std::string &axes)
{
    return in_robot(R"(<link name="base_link"/><link name="tool"/><joint name="j1" type="revolute"><parent link="base_link"/><child link="tool"/><limit effort="1" velocity="1"/>)" +
                    axes + "</joint>");
}

int line_of(const std::string &text, std::string_view piece)
{
    return 1 + static_cast<int>(std::count(text.begin(), text.begin() + static_cast<std::ptrdiff_t>(text.find(piece)), '\n'));
}

// Whether exactly one record names the item, as ignored content dropped on the line it is written on.
bool dropped_once(const reading &result, std::string_view item, int line)
{
    const auto names = [item](const meios::captured_diagnostic &one) { return one.message.find(item) != std::string::npos; };
    const auto found = std::ranges::find_if(result.records, names);
    return std::ranges::count_if(result.records, names) == 1 && found->code == meios::diagnostic_code::ignored_extension_dropped && found->loc.line == line;
}

}

TEST_CASE("foreign content of a repeated element the reader ignores is named with its line and not delivered", "[urdf][extension]")
{
    const std::string axes   = revolute("<axis xyz=\"0 0 1\">\n<sim:read/></axis><axis xyz=\"1 0 0\">\n<sim:unread><sim:within/></sim:unread>\n<gazebo/></axis>");
    const std::string shapes = in_link("<visual><geometry><cylinder radius=\"1\" length=\"1\">\n<sim:unread/></cylinder><box size=\"1 1 1\"><sim:read/></box></geometry></visual>");

    const reading axis  = read_text(axes);
    const reading shape = read_text(shapes);

    CHECK(placed(axis) == anchors{"read @ joint:j1:0:axis"});
    CHECK(dropped_once(axis, "dropping element <sim:unread> under <axis>: the reader ignores the <axis> that holds it", line_of(axes, "<sim:unread")));
    CHECK(dropped_once(axis, "dropping element <gazebo> under <axis>: the reader ignores the <axis> that holds it", line_of(axes, "<gazebo")));
    CHECK(axis.records.size() == 2);
    CHECK(logged_levels(axes) == std::vector<meios::level>(2, meios::level::warn));
    CHECK(placed(shape) == anchors{"read @ visual:base_link:0:geometry/box"});
    CHECK(dropped_once(shape, "dropping element <sim:unread> under <cylinder>: the reader ignores the <cylinder> that holds it", line_of(shapes, "<sim:unread")));
    CHECK(shape.records.size() == 1);
}

TEST_CASE("a foreign attribute on or inside a repeated element is named at its value and not delivered", "[urdf][extension]")
{
    const std::string inertia = R"(<inertia ixx="1" ixy="0" ixz="0" iyy="1" iyz="0" izz="1"/>)";
    const std::string text    = in_link("<inertial><mass value=\"1\"/>" + inertia + "</inertial>\n<inertial sim:k=\n\"1\"><mass value=\"2\"\nsim:m=\"2\"/>" + inertia + "</inertial>");
    const reading result      = read_text(text);

    CHECK(placed(result).empty());
    CHECK(dropped_once(result, "dropping attribute 'sim:k' on <inertial>: the reader ignores the <inertial> that holds it", line_of(text, "\"1\"><mass value=\"2\"")));
    CHECK(dropped_once(result, "dropping attribute 'sim:m' on <mass>: the reader ignores the <inertial> that holds it", line_of(text, "sim:m")));
    CHECK(result.records.size() == 2);
    CHECK(logged_levels(text) == std::vector<meios::level>(2, meios::level::warn));
}

TEST_CASE("a foreign attribute written twice on an ignored element is named once", "[urdf][extension]")
{
    const reading result = read_text(revolute(R"(<axis xyz="0 0 1"/><axis xyz="1 0 0" sim:k="1" sim:k="2"/>)"), meios::strictness::warn);

    CHECK(placed(result).empty());
    CHECK(coded(result, meios::diagnostic_code::ignored_extension_dropped, "'sim:k'") == 1);
    CHECK(coded(result, meios::diagnostic_code::duplicate_attribute) == 1);
    CHECK(result.records.size() == 2);
}

TEST_CASE("foreign content of any repeated element or passed-over shape is named once and not delivered", "[urdf][extension]")
{
    const std::string box     = "<geometry><box size=\"1 1 1\"/></geometry>";
    const std::string inertia = R"(<inertia ixx="1" ixy="0" ixz="0" iyy="1" iyz="0" izz="1"/>)";
    const std::string color   = "<color rgba=\"1 0 0 1\"/>";
    const std::vector<std::string> documents{
            in_link("<visual>" + box + "<origin/><origin><sim:x/></origin></visual>"),
            in_link("<visual><geometry><mesh filename=\"m.stl\"><sim:x/></mesh><box size=\"1 1 1\"/></geometry></visual>"),
            in_link("<visual>" + box + "<material name=\"red\">" + color + "</material><material name=\"blue\"><sim:x/></material></visual>"),
            in_robot("<material name=\"red\">" + color + "<color rgba=\"0 0 1 1\"><sim:x/></color></material><link name=\"base_link\"/>"),
            in_link("<inertial><mass value=\"1\"/>" + inertia + "</inertial><inertial><mass value=\"1\"/><mass value=\"2\"><sim:x/></mass>" + inertia + "</inertial>"),
    };
    for(const std::string &text : documents)
    {
        CAPTURE(text);
        const reading result = read_text(text);
        CHECK(placed(result).empty());
        CHECK(dropped_once(result, "dropping element <sim:x>", 1));
        CHECK(result.records.size() == 1);
    }
}

TEST_CASE("xacro, unknown and unbound content of an ignored element keeps its own warning", "[urdf][extension]")
{
    const reading result = read_text(revolute(R"(<axis xyz="0 0 1"/><axis xyz="1 0 0"><xacro:if/><mystery/><p:x/></axis>)"));

    CHECK(placed(result).empty());
    CHECK(coded(result, meios::diagnostic_code::unknown_element, "<xacro:if>") == 1);
    CHECK(coded(result, meios::diagnostic_code::unknown_element, "<mystery>") == 1);
    CHECK(coded(result, meios::diagnostic_code::unbound_prefix, "<p:x>") == 1);
    CHECK(result.records.size() == 3);
}

TEST_CASE("foreign content of the elements the reader takes is delivered without a warning", "[urdf][extension]")
{
    const std::string solid = "<origin sim:k=\"1\"/><geometry><box size=\"1 1 1\"><sim:x/></box></geometry>";
    const std::string first = "<inertial sim:k=\"1\"><mass value=\"1\"/>" + std::string(R"(<inertia ixx="1" ixy="0" ixz="0" iyy="1" iyz="0" izz="1"/></inertial>)");
    const reading result =
            read_text(in_link(first + "<visual>" + solid + "</visual><visual>" + solid + "</visual><collision>" + solid + "</collision><collision>" + solid + "</collision>"));

    CHECK(placed(result).size() == 9);
    CHECK(result.records.empty());
}

TEST_CASE("extension content lost in an ignored element withdraws only the parse claim", "[urdf][extension]")
{
    for(const std::string item : {"<axis xyz=\"1 0 0\"><sim:x/></axis>", "<axis xyz=\"1 0 0\"><gazebo/></axis>", "<axis xyz=\"1 0 0\" sim:k=\"1\"/>"})
    {
        CAPTURE(item);
        const meios::completeness claims = meios::claims_from(read_text(revolute("<axis xyz=\"0 0 1\"/>" + item)).records);
        CHECK(claims == (meios::completeness::topology_valid | meios::completeness::deployment_complete));
    }
    CHECK(meios::claims_from(read_text(revolute(R"(<axis xyz="0 0 1"><sim:x/></axis><axis xyz="1 0 0"/>)")).records) == meios::all_claims);
}
