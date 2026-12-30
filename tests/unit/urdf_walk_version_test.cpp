#include <meios/urdf.h>
#include <meios/model.h>
#include <meios/bundle.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <sstream>
#include <filesystem>

namespace
{

std::filesystem::path fixture(const std::string &name)
{
    return std::filesystem::path{ MEIOS_URDF_FIXTURE_DIR } / name;
}

struct robot_capture
{
    meios::robot_info info;

    void on_robot(const meios::robot_info &robot) { info = robot; }
    void on_material(const meios::material<double> &) {}
    void on_link(const meios::link<double> &) {}
    void on_joint(const meios::joint<double> &) {}
    void finish() {}
};

meios::model<double> loaded_model(const std::string &name)
{
    meios::expected<meios::load_result, meios::load_error> loaded = meios::load_urdf(fixture(name));
    REQUIRE(loaded);
    return loaded->robot;
}

// The saved document opens with an XML declaration that also spells version=, so only the robot start tag counts.
std::string robot_tag(const std::string &document)
{
    const std::string::size_type at = document.find("<robot");
    return document.substr(at, document.find('>', at) - at);
}

std::string flattened(const meios::model<double> &robot)
{
    std::ostringstream out;
    meios::log_sink log;
    REQUIRE(meios::flatten(robot, out, log).status == meios::emit_status::ok);
    return robot_tag(out.str());
}

}

TEST_CASE("a loaded model keeps the version its document declares, and none where it declares none", "[urdf][walk]")
{
    CHECK(loaded_model("profile/version_supported.urdf").version.value_or("") == "1.0");
    CHECK_FALSE(loaded_model("profile/origin_xyz_ok.urdf").version.has_value());
}

TEST_CASE("a sink driven through load_urdf_into receives the version the document declares", "[urdf][walk]")
{
    robot_capture silent;
    robot_capture logged;
    robot_capture undeclared;
    meios::log_sink log;
    meios::load_urdf_into(fixture("profile/version_supported.urdf"), meios::urdf_load_options{}, silent);
    meios::load_urdf_into(fixture("profile/version_supported.urdf"), meios::urdf_load_options{}, logged, log);
    meios::load_urdf_into(fixture("profile/origin_xyz_ok.urdf"), meios::urdf_load_options{}, undeclared);
    CHECK(silent.info.name == "version_supported");
    CHECK(silent.info.version.value_or("") == "1.0");
    CHECK(logged.info.name == "version_supported");
    CHECK(logged.info.version.value_or("") == "1.0");
    CHECK_FALSE(undeclared.info.version.has_value());
}

TEST_CASE("a flattened load writes the declared version on its robot element, and none where none was declared",
          "[urdf][walk]")
{
    CHECK(flattened(loaded_model("profile/version_supported.urdf")).find("version=\"1.0\"") != std::string::npos);
    CHECK(flattened(loaded_model("profile/origin_xyz_ok.urdf")).find("version=") == std::string::npos);
}

TEST_CASE("a replayed model hands its version to the sink and to a world_recorder", "[urdf][walk]")
{
    meios::model<double> robot{};
    robot.name = "rig";
    robot.version = "1.0";
    robot.links.emplace_back().name = "base";
    robot_capture staged;
    robot_capture replayed;
    meios::log_sink log;
    meios::world_recorder recorder(log, meios::topology_policy::fail);
    meios::replay_model(robot, staged, log);
    meios::replay(robot, replayed);
    meios::replay_model(robot, recorder, log);
    CHECK(staged.info.version.value_or("") == "1.0");
    CHECK(replayed.info.version.value_or("") == "1.0");
    CHECK(recorder.ok());
    CHECK(recorder.result().version.value_or("") == "1.0");
}
