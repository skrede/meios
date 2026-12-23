#include "bundle_extension_probe.h"

#include <meios/model.h>
#include <meios/bundle.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <utility>

using meios::extension_owner;

namespace
{

using anchor_pair = std::pair<meios::extension_anchor, meios::extension_anchor>;

meios::model<double> fixed_robot()
{
    meios::model<double> robot = full_robot();
    robot.joints.front().kind  = meios::joint_kind::fixed;
    robot.joints.front().limits.reset();
    return robot;
}

std::vector<anchor_pair> one_element_twice()
{
    return {
            {at(extension_owner::link, "base_link"), at(extension_owner::link, "base_link", 1)},
            {at(extension_owner::robot, ""), at(extension_owner::robot, "r")},
            {at(extension_owner::inertial, "base_link"), at(extension_owner::inertial, "base_link", 3)},
            {at(extension_owner::material, "steel"), at(extension_owner::material, "steel", 1)},
            {at(extension_owner::joint, "j1", 0, "axis"), at(extension_owner::joint, "j1", 2, "axis")},
    };
}

meios::material<double> named_material(std::string name)
{
    meios::material<double> built{};
    built.name = std::move(name);
    return built;
}

std::vector<meios::extension_anchor> into_another_record()
{
    return {
            at(extension_owner::robot, "", 0, "link"),
            at(extension_owner::link, "base_link", 0, "visual/geometry"),
            at(extension_owner::link, "base_link", 0, "inertial"),
            at(extension_owner::visual, "base_link", 1, "material"),
            at(extension_owner::visual, "base_link", 1, "material/texture"),
    };
}

}

TEST_CASE("one attribute twice on an element is refused whatever anchors name the element", "[bundle][extension]")
{
    std::size_t index = 0;
    for(const auto &[first, second] : one_element_twice())
    {
        INFO("pair " << index++);
        meios::model<double> robot = fixed_robot();
        robot.extensions.push_back(attribute("urn:a", "k", "1", first));
        robot.extensions.push_back(attribute("urn:a", "k", "2", second));

        const written result = write(robot);
        CHECK(result.status == meios::emit_status::unwritable);
        CHECK(result.text.empty());
        CHECK(result.errors == 1);
        CHECK(coded(result, meios::diagnostic_code::unwritable_model) == 1);
    }
}

TEST_CASE("an attribute on two elements, and one local name in two namespaces, are written", "[bundle][extension]")
{
    meios::model<double> robot = full_robot();
    robot.extensions.push_back(attribute("urn:a", "k", "1", at(extension_owner::visual, "base_link", 0)));
    robot.extensions.push_back(attribute("urn:a", "k", "2", at(extension_owner::visual, "base_link", 1)));
    robot.extensions.push_back(attribute("urn:a", "k", "3", at(extension_owner::link, "tool")));
    robot.extensions.push_back(attribute("urn:b", "k", "4", at(extension_owner::link, "tool")));

    const written result = write(robot);
    REQUIRE(result.status == meios::emit_status::ok);
    REQUIRE(result.records.empty());
    REQUIRE(before(result.text, "<visual ns0:k=\"1\">", "<visual ns0:k=\"2\">"));
    REQUIRE(result.text.find("<link name=\"tool\" ns0:k=\"3\" ns1:k=\"4\" />") != std::string::npos);
}

TEST_CASE("an anchor whose path leads into another record is skipped with a warning", "[bundle][extension]")
{
    for(const meios::extension_anchor &anchor : into_another_record())
    {
        INFO("owner " << static_cast<int>(anchor.owner) << " path " << anchor.path);
        meios::model<double> robot                              = full_robot();
        robot.links.front().visuals[1].material_inline          = named_material("skin");
        robot.links.front().visuals[1].material_inline->texture = "skin.png";
        robot.extensions.push_back(element("urn:x", "lost", anchor));
        robot.extensions.push_back(element("urn:y", "kept", at(extension_owner::link, "tool")));

        const written result = write(robot);
        CHECK(result.status == meios::emit_status::ok);
        CHECK(result.errors == 0);
        CHECK(result.records.size() == 1);
        CHECK(coded(result, meios::diagnostic_code::unwritable_model) == 1);
        CHECK(result.text.find("<ns0:kept />") != std::string::npos);
        CHECK(result.text.find("urn:x") == std::string::npos);
    }
}

TEST_CASE("an extension is written in a visual's material that a load leaves in the visual", "[bundle][extension]")
{
    meios::model<double> robot = full_robot();
    meios::link<double> &base  = robot.links.front();
    SECTION("a reference by name")
    {
        base.visuals[0].material_ref = "steel";
    }
    SECTION("an inline material without a name")
    {
        base.visuals[0].material_inline        = named_material("");
        base.visuals[0].material_inline->color = meios::rgba<double>{1.0, 0.0, 0.0, 1.0};
    }
    robot.extensions.push_back(element("urn:x", "shine", at(extension_owner::visual, "base_link", 0, "material")));

    const written result = write(robot);
    REQUIRE(result.status == meios::emit_status::ok);
    REQUIRE(coded(result, meios::diagnostic_code::unwritable_model) == 0);
    REQUIRE(result.text.find("<ns0:shine />\n      </material>") != std::string::npos);
}
