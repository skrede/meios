#include "bundle_writer_pkg_fixture.h"
#include "bundle_writer_joint_fixture.h"

#include <meios/io.h>
#include <meios/model.h>
#include <meios/bundle.h>

#include <meios/diagnostic/capturing_log_sink.h>

#include <catch2/catch_test_macros.hpp>

#include <filesystem>

TEST_CASE("a joint without a spring is written with its damping and friction", "[bundle][writer]")
{
    const written result = flattened(elbow(meios::joint_kind::revolute));
    CHECK(result.status == meios::emit_status::ok);
    CHECK(result.records.empty());
    CHECK(result.text ==
          "<?xml version=\"1.0\"?>\n<robot name=\"arm\">\n  <link name=\"upper\" />\n  <link name=\"lower\" />\n"
          "  <joint name=\"elbow\" type=\"revolute\">\n    <parent link=\"upper\" />\n    <child link=\"lower\" />\n"
          "    <origin xyz=\"0.0 0.0 0.0\" rpy=\"0.0 0.0 0.0\" />\n    <axis xyz=\"0.0 0.0 1.0\" />\n"
          "    <limit lower=\"-1.0\" upper=\"1.0\" effort=\"10.0\" velocity=\"20.0\" />\n    <dynamics damping=\"0.5\" friction=\"0.25\" />\n  </joint>\n</robot>\n");
}

TEST_CASE("a spring is refused, by its stiffness or its reference alone", "[bundle][writer]")
{
    for(const double number : {2.0, -2.0, unbounded, no_number})
    {
        meios::joint<double> stiff  = elbow(meios::joint_kind::revolute);
        stiff.dyn->spring_stiffness = number;
        check_refused(stiff, "spring");

        meios::joint<double> referenced  = elbow(meios::joint_kind::prismatic);
        referenced.dyn->spring_reference = number;
        check_refused(referenced, "spring");
    }
}

TEST_CASE("a ball joint keeps the code and the words of its refusal", "[bundle][writer]")
{
    meios::joint<double> socket  = elbow(meios::joint_kind::ball);
    socket.dyn->spring_stiffness = 2.0;
    check_refused(socket, "joint 'elbow' is a ball joint, and URDF has no ball joint", meios::diagnostic_code::unwritable_joint_kind);
}

TEST_CASE("a sprung joint is not bundled, and no folder is made", "[bundle][writer]")
{
    const std::filesystem::path root = scratch_root("sprung");

    meios::joint<double> sprung  = elbow(meios::joint_kind::revolute);
    sprung.dyn->spring_stiffness = 2.0;
    meios::log_sink silent;
    meios::capturing_log_sink log{silent};
    meios::source_stack sources;
    meios::scanner_registry registry;
    meios::emit_result out{meios::emit_status::ok, 0, 0};
    meios::bundle_to_folder(arm_with(sprung), sources, registry, {root, "arm", meios::collision_options{false}, false}, out, log);

    CHECK(out.status == meios::emit_status::unwritable);
    CHECK(log.errors() == 1);
    CHECK_FALSE(std::filesystem::exists(root));
    std::filesystem::remove_all(root);
}
