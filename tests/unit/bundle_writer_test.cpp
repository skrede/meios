#include "bundle_writer_fixture.h"

#include <meios/model.h>
#include <meios/bundle.h>

#include <meios/diagnostic/capturing_log_sink.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <sstream>

namespace
{

meios::tree<double> sample_tree(meios::joint_kind kind = meios::joint_kind::continuous)
{
    meios::tree<double> robot;
    robot.name = "gen";

    meios::material<double> mat{};
    mat.name    = "red";
    mat.color   = meios::rgba<double>{1.0, 0.0, 0.0, 1.0};
    mat.texture = std::string("tex.png");
    robot.materials.push_back(mat);

    meios::link<double> base{};
    base.name = "base";
    meios::visual<double> vis{};
    vis.geom.shape = meios::box<double>{meios::vector3<double>{1.0, 2.0, 3.0}};
    base.visuals.push_back(vis);
    robot.links.push_back(base);

    meios::link<double> tool{};
    tool.name = "tool";
    robot.links.push_back(tool);

    meios::joint<double> edge{};
    edge.name   = "j1";
    edge.kind   = kind;
    edge.parent = "base";
    edge.child  = "tool";
    edge.axis   = meios::vector3<double>{0.0, 0.0, 1.0};
    robot.joints.push_back(edge);

    return robot;
}

meios::model<double> sample_model()
{
    const meios::tree<double> staged = sample_tree();
    meios::model<double> robot{};
    robot.name      = staged.name;
    robot.materials = staged.materials;
    robot.links     = staged.links;
    robot.joints    = staged.joints;
    return robot;
}

}

TEST_CASE("emit_status stringifies for the diagnostic channel", "[bundle][writer]")
{
    REQUIRE(meios::to_string(meios::emit_status::ok) == "ok");
    REQUIRE(meios::to_string(meios::emit_status::xml_unencodable) == "xml_unencodable");
    REQUIRE(meios::to_string(meios::emit_status::io_error) == "io_error");
    REQUIRE(meios::to_string(meios::emit_status::unwritable) == "unwritable");
}

TEST_CASE("a resolved tree replays to a single well-formed flat urdf", "[bundle][writer]")
{
    capture_log log;
    std::ostringstream out;
    meios::urdf_writer writer(out, log);
    const meios::tree<double> robot = sample_tree();
    meios::replay(robot, writer);

    REQUIRE(writer.status().status == meios::emit_status::ok);
    const std::string urdf = out.str();
    REQUIRE(urdf.find("<robot") != std::string::npos);
    REQUIRE(urdf.find("<material") != std::string::npos);
    REQUIRE(urdf.find("<link") != std::string::npos);
    REQUIRE(urdf.find("<box") != std::string::npos);
    REQUIRE(urdf.find("<joint") != std::string::npos);
    REQUIRE(urdf.find("<axis") != std::string::npos);

    capture_log relog;
    const meios::tree<double> round = reparse(urdf, relog);
    REQUIRE(round.links.size() == robot.links.size());
    REQUIRE(round.joints.size() == robot.joints.size());
    REQUIRE(round.joints[0].kind == meios::joint_kind::continuous);
}

TEST_CASE("an inline visual material survives read->flatten with its color verbatim", "[bundle][writer]")
{
    capture_log log;
    const char *src                 = "<robot name=\"r\">"
                                      "<link name=\"base\"><visual><geometry><box size=\"1 1 1\"/></geometry>"
                                      "<material name=\"red\"><color rgba=\"1 0 0 1\"/></material></visual></link>"
                                      "</robot>";
    const meios::tree<double> robot = reparse(src, log);

    std::ostringstream out;
    meios::urdf_writer writer(out, log);
    meios::replay(robot, writer);

    REQUIRE(writer.status().status == meios::emit_status::ok);
    REQUIRE(out.str().find("color rgba") != std::string::npos);
}

TEST_CASE("a ball joint is refused with a typed error naming it, and nothing is written", "[bundle][writer]")
{
    meios::log_sink silent;
    meios::capturing_log_sink log{silent};
    std::ostringstream out;
    meios::urdf_writer writer(out, log);
    meios::replay(sample_tree(meios::joint_kind::ball), writer);

    REQUIRE(writer.status().status == meios::emit_status::unwritable);
    REQUIRE(out.str().empty());
    REQUIRE(log.errors() == 1);
    const meios::captured_diagnostic refusal = *log.first();
    REQUIRE(refusal.code == meios::diagnostic_code::unwritable_joint_kind);
    REQUIRE(refusal.message.find("'j1'") != std::string::npos);
}

TEST_CASE("the same model with a revolute joint in place of the ball joint writes and reports ok", "[bundle][writer]")
{
    meios::log_sink silent;
    meios::capturing_log_sink log{silent};
    std::ostringstream out;
    meios::urdf_writer writer(out, log);
    meios::replay(sample_tree(meios::joint_kind::revolute), writer);

    REQUIRE(writer.status().status == meios::emit_status::ok);
    REQUIRE(log.errors() == 0);
    REQUIRE(out.str().find("type=\"revolute\"") != std::string::npos);
}

TEST_CASE("a frame the writer cannot take leaves the flattened bytes unchanged and is reported once", "[bundle][writer]")
{
    capture_log bare_levels;
    meios::capturing_log_sink bare_log{bare_levels};
    std::ostringstream bare;
    meios::model<double> robot = sample_model();
    REQUIRE(meios::flatten(robot, bare, bare_log).status == meios::emit_status::ok);

    robot.frames.emplace_back().name = "tool_tip";
    capture_log framed_levels;
    meios::capturing_log_sink framed_log{framed_levels};
    std::ostringstream framed;
    REQUIRE(meios::flatten(robot, framed, framed_log).status == meios::emit_status::ok);

    CHECK(framed.str() == bare.str());
    REQUIRE(framed_log.size() == bare_log.size() + 1);
    const meios::captured_diagnostic report = framed_log.records().back();
    CHECK(report.code == meios::diagnostic_code::undelivered_data);
    CHECK(report.message == "1 frame not delivered: the sink has no on_frame");
    CHECK(framed_levels.levels.back() == meios::level::info);
}
