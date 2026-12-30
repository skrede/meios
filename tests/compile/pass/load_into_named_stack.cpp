// The control for the temporary-stack case next door: it compiles the same headers and call in ALL, so that case's
// failure is attributable to the deleted overload rather than to a missing header.
#include <meios/urdf.h>

#include <meios/io/source_stack.h>

#ifdef MEIOS_TEST_HAS_ROS_PACKAGE
    #include <meios/ros/ros_package_source.h>
#endif

#include <filesystem>

namespace
{

struct scene_builder
{
    void on_robot(const meios::robot_info &) {}
    void on_material(const meios::material<double> &) {}
    void on_link(const meios::link<double> &) {}
    void on_joint(const meios::joint<double> &) {}
    void finish() {}
};

}

int main()
{
    const std::filesystem::path path = "robot.urdf";
    scene_builder sink;
    meios::log_sink silent;
    meios::capturing_log_sink log{silent};
    meios::source_stack sources;
#ifdef MEIOS_TEST_HAS_ROS_PACKAGE
    sources.push_back(meios::source_handle(meios::ros_package_source({}, {}, log)));
#endif
    const meios::load_summary summary = meios::load_urdf_into(path, meios::urdf_load_options{}, sources, sink, log);
    return summary.diagnostics.empty() ? 0 : 1;
}
