#include <meios/urdf.h>

namespace
{

// Its accepts_loops is not const, so no replay could ask it, and it would be handed a loop that it says it cannot take.
struct sink_mutable_accepts_loops
{
    bool accepts_loops() { return false; }
    void on_robot(const meios::robot_info &) {}
    void on_material(const meios::material<double> &) {}
    void on_link(const meios::link<double> &) {}
    void on_joint(const meios::joint<double> &) {}
    void on_loop(const meios::loop_constraint<double> &) {}
    void finish() {}
};

}

void probe(const meios::model<double> &robot, sink_mutable_accepts_loops &sink, meios::log_sink &log)
{
    meios::replay_model(robot, sink, log);
}
