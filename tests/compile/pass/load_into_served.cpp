// The control for the temporary-stack case of a served document: it compiles the same headers and call, so that case's
// failure is attributable to the deleted overload rather than to a missing header.
#include <meios/urdf.h>

#include <meios/io/source_stack.h>
#include <meios/io/served_reference.h>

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
    const meios::served_reference document{"p", "robot.urdf"};
    scene_builder sink;
    meios::log_sink silent;
    meios::capturing_log_sink log{silent};
    meios::source_stack sources;
    const meios::load_summary summary = meios::load_urdf_into(document, meios::urdf_load_options{}, sources, sink, log);
    return summary.diagnostics.empty() ? 0 : 1;
}
