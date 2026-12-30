#include "bundle_writer_pkg_fixture.h"
#include "bundle_writer_joint_fixture.h"

#include <meios/io.h>
#include <meios/model.h>
#include <meios/bundle.h>

#include <meios/diagnostic/capturing_log_sink.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <sstream>
#include <optional>
#include <filesystem>

namespace
{

class warning_counter : public meios::log_sink
{
public:
    warning_counter() : warnings(0) {}

    using meios::log_sink::log;

    void log(meios::level lvl, meios::diagnostic_code, const meios::source_location &, const std::string &) override
    {
        warnings += lvl == meios::level::warn ? 1 : 0;
    }

    int warnings;
};

meios::collision<double> ball(std::optional<double> mu)
{
    meios::collision<double> col{};
    col.geom = meios::geometry<double>{meios::sphere<double>{0.1}};
    if(mu)
    {
        meios::ode_friction<double> ode{};
        ode.mu   = mu;
        col.surf = meios::surface<double>{ode, std::nullopt};
    }
    return col;
}

meios::model<double> rubbing_arm(bool rough)
{
    const std::optional<double> mu = rough ? std::optional<double>{0.8} : std::nullopt;
    meios::model<double> robot     = arm_with(elbow(meios::joint_kind::revolute));
    robot.links[0].collisions      = {ball(mu), ball(std::nullopt), ball(mu)};
    robot.links[0].origin_loc      = meios::source_location{"arm.sdf", 3, 5};
    robot.links[1].collisions      = {ball(mu)};
    return robot;
}

written flattened_arm(bool rough)
{
    warning_counter counter;
    meios::capturing_log_sink log{counter};
    std::ostringstream out;
    const meios::emit_status status = meios::flatten(rubbing_arm(rough), out, log).status;
    CHECK(counter.warnings == static_cast<int>(log.size()));
    return {status, out.str(), log.records()};
}

void check_warning(const meios::captured_diagnostic &record, const std::string &message, int line)
{
    CHECK(record.code == meios::diagnostic_code::undelivered_data);
    CHECK(record.message == message);
    CHECK(record.loc.line == line);
}

}

TEST_CASE("flatten writes a model without its friction and says so once for each link", "[bundle][writer]")
{
    const written smooth = flattened_arm(false);
    const written rough  = flattened_arm(true);
    CHECK(smooth.records.empty());
    CHECK(rough.status == meios::emit_status::ok);
    CHECK_FALSE(rough.text.empty());
    CHECK(rough.text == smooth.text);
    REQUIRE(rough.records.size() == 2);
    check_warning(rough.records[0], "leaving out the friction of 2 collisions of link 'upper', which URDF cannot hold", 3);
    check_warning(rough.records[1], "leaving out the friction of 1 collision of link 'lower', which URDF cannot hold", 0);
}

TEST_CASE("a bundle of a model with friction is written, with the same warnings", "[bundle][writer]")
{
    const std::filesystem::path root = scratch_root("friction");
    meios::log_sink silent;
    meios::capturing_log_sink log{silent};
    meios::source_stack sources;
    meios::scanner_registry registry;
    meios::emit_result out{meios::emit_status::ok, 0, 0};
    meios::bundle_to_folder(rubbing_arm(true), sources, registry, {root, "arm", meios::collision_options{false}, false}, out, log);
    CHECK(out.status == meios::emit_status::ok);
    CHECK(log.records().size() == 2);
    CHECK(log.errors() == 0);
    std::filesystem::remove_all(root);
}
