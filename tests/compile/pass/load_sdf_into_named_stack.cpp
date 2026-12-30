// The control for the two temporary-stack cases of SDF: it compiles the same headers and calls, so their failure is
// attributable to the deleted overloads rather than to a missing header.
#include <meios/sdf.h>

#include <meios/io/source_stack.h>
#include <meios/io/served_reference.h>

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
    const std::filesystem::path path = "robot.sdf";
    const meios::served_reference document{"p", "robot.sdf"};
    scene_builder sink;
    meios::log_sink silent;
    meios::capturing_log_sink log{silent};
    meios::source_stack sources;
    const meios::load_summary named  = meios::load_sdf_into(path, meios::sdf_load_options{}, sources, sink, log);
    const meios::load_summary served = meios::load_sdf_into(document, meios::sdf_load_options{}, sources, sink, log);
    return named.diagnostics.empty() && served.diagnostics.empty() ? 0 : 1;
}
