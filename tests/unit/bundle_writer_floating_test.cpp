#include "bundle_writer_pkg_fixture.h"
#include "bundle_writer_joint_fixture.h"

#include <meios/io.h>
#include <meios/model.h>
#include <meios/bundle.h>

#include <meios/diagnostic/capturing_log_sink.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <sstream>
#include <utility>
#include <optional>
#include <filesystem>

static_assert(meios::takes_floating_roots<meios::urdf_writer>);

namespace
{

meios::floating_root<double> floating(const std::string &link, std::optional<meios::source_location> at, double height = 0.5)
{
    meios::floating_root<double> root{};
    root.link                  = link;
    root.initial.translation.z = height;
    root.origin_loc            = std::move(at);
    return root;
}

meios::model<double> arm_floating(const std::vector<meios::floating_root<double>> &roots)
{
    meios::model<double> robot = arm_with(elbow(meios::joint_kind::revolute));
    robot.floating_roots       = roots;
    return robot;
}

written flattened_model(const meios::model<double> &robot)
{
    meios::log_sink silent;
    meios::capturing_log_sink log{silent};
    std::ostringstream out;
    const meios::emit_status status = meios::flatten(robot, out, log).status;
    return {status, out.str(), log.records()};
}

written bundled_model(const meios::model<double> &robot, const std::filesystem::path &root)
{
    meios::log_sink silent;
    meios::capturing_log_sink log{silent};
    meios::source_stack sources;
    meios::scanner_registry registry;
    meios::emit_result out{meios::emit_status::ok, 0, 0};
    meios::bundle_to_folder(robot, sources, registry, {root, "arm", meios::collision_options{false}, false}, out, log);
    CHECK(log.errors() == log.size());
    return {out.status, {}, log.records()};
}

void check_record(const meios::captured_diagnostic &record, const std::string &link, const meios::source_location &at)
{
    CHECK(record.code == meios::diagnostic_code::unwritable_model);
    CHECK(record.message == "link '" + link + "' floats freely, and URDF cannot hold its place in the world");
    CHECK(record.loc.file == at.file);
    CHECK(record.loc.line == at.line);
}

}

TEST_CASE("a model with a floating root is not flattened, wherever the root stands", "[bundle][writer]")
{
    for(const double height : {0.5, 0.0})
    {
        CAPTURE(height);
        const written result = flattened_model(arm_floating({floating("upper", meios::source_location{"arm.sdf", 4, 5}, height)}));
        CHECK(result.status == meios::emit_status::unwritable);
        CHECK(result.text.empty());
        REQUIRE(result.records.size() == 1);
        check_record(result.records.front(), "upper", {"arm.sdf", 4, 5});
    }
}

TEST_CASE("a model with a floating root is not flattened with its sources either", "[bundle][writer]")
{
    meios::log_sink silent;
    meios::capturing_log_sink log{silent};
    meios::source_stack sources;
    std::ostringstream out;
    const meios::model<double> robot = arm_floating({floating("upper", meios::source_location{"arm.sdf", 4, 5})});
    CHECK(meios::flatten(robot, sources, out, log).status == meios::emit_status::unwritable);
    CHECK(out.str().empty());
    CHECK(log.errors() == 1);
}

TEST_CASE("each floating root is refused in the order of the model", "[bundle][writer]")
{
    const written result = flattened_model(arm_floating({floating("lower", meios::source_location{"arm.sdf", 9, 5}), floating("upper", meios::source_location{"arm.sdf", 4, 5})}));
    CHECK(result.status == meios::emit_status::unwritable);
    CHECK(result.text.empty());
    REQUIRE(result.records.size() == 2);
    check_record(result.records[0], "lower", {"arm.sdf", 9, 5});
    check_record(result.records[1], "upper", {"arm.sdf", 4, 5});
}

TEST_CASE("a model with floating roots is not bundled, and no folder is made", "[bundle][writer]")
{
    const std::filesystem::path root = scratch_root("floating");
    const written result             = bundled_model(arm_floating({floating("upper", meios::source_location{"arm.sdf", 4, 5}), floating("lower", std::nullopt)}), root);
    CHECK(result.status == meios::emit_status::unwritable);
    REQUIRE(result.records.size() == 2);
    check_record(result.records[0], "upper", {"arm.sdf", 4, 5});
    check_record(result.records[1], "lower", {"arm", 0, 0});
    CHECK_FALSE(std::filesystem::exists(root));
    std::filesystem::remove_all(root);
}

TEST_CASE("the same model without its floating roots is written", "[bundle][writer]")
{
    const written result = flattened_model(arm_floating({}));
    CHECK(result.status == meios::emit_status::ok);
    CHECK(result.records.empty());
    CHECK(result.text == flattened(elbow(meios::joint_kind::revolute)).text);
    CHECK_FALSE(result.text.empty());
}
