#include <meios/urdf.h>

#include <meios/io/source_stack.h>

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
    const meios::load_summary summary = meios::load_urdf_into(path, meios::urdf_load_options{}, meios::source_stack{}, sink, log);
    return summary.diagnostics.empty() ? 0 : 1;
}
