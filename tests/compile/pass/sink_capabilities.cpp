#include <meios/model.h>

namespace
{

struct five_member_sink
{
    void on_robot(const meios::robot_info &) {}
    void on_material(const meios::material<double> &) {}
    void on_link(const meios::link<double> &) {}
    void on_joint(const meios::joint<double> &) {}
    void finish() {}
};

struct misspelled_loop_sink : five_member_sink
{
    void on_loops(const meios::loop_constraint<double> &) {}
};

struct float_frame_sink : five_member_sink
{
    void on_frame(const meios::frame<float> &) {}
};

struct float_sink
{
    void on_robot(const meios::robot_info &) {}
    void on_material(const meios::material<float> &) {}
    void on_link(const meios::link<float> &) {}
    void on_joint(const meios::joint<float> &) {}
    void on_frame(const meios::frame<float> &) {}
    void finish() {}
};

static_assert(meios::model_sink<five_member_sink>);
static_assert(!meios::takes_frames<five_member_sink>);
static_assert(!meios::takes_extensions<five_member_sink>);
static_assert(!meios::takes_floating_roots<five_member_sink>);
static_assert(!meios::takes_loops<five_member_sink>);

static_assert(meios::takes_frames<meios::world_recorder>);
static_assert(meios::takes_extensions<meios::world_recorder>);
static_assert(meios::takes_floating_roots<meios::world_recorder>);
static_assert(meios::takes_loops<meios::world_recorder>);

static_assert(meios::model_sink<meios::pod_recorder<meios::closed_chain<>>>);
static_assert(meios::takes_loops<meios::pod_recorder<meios::closed_chain<>>>);
static_assert(meios::model_sink<meios::pod_recorder<meios::tree<>>>);
static_assert(!meios::takes_loops<meios::pod_recorder<meios::tree<>>>);

static_assert(meios::model_sink<misspelled_loop_sink>);
static_assert(!meios::takes_loops<misspelled_loop_sink>);

static_assert(meios::model_sink<float_frame_sink>);
static_assert(!meios::takes_frames<float_frame_sink, double>);

static_assert(meios::model_sink<float_sink, float>);
static_assert(meios::takes_frames<float_sink, float>);
static_assert(!meios::takes_frames<float_sink, double>);

}
