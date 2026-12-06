#include <meios/urdf.h>

namespace
{

// Omits finish(), so the model_sink concept must reject it at parse, before the erased vtable.
struct sink_missing_finish
{
    void on_robot(const meios::robot_info &) {}
    void on_material(const meios::material<double> &) {}
    void on_link(const meios::link<double> &) {}
    void on_joint(const meios::joint<double> &) {}
};

}

void probe(meios::basic_parser<meios::urdf_reader> &parser, sink_missing_finish &sink)
{
    parser.parse("", sink);
}
