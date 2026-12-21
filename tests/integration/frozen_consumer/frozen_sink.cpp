#include <meios/urdf.h>
#include <meios/model.h>
#include <meios/bundle.h>

#include <array>
#include <string>
#include <cstddef>
#include <cstdint>
#include <sstream>
#include <variant>
#include <iostream>
#include <string_view>

namespace
{

struct tally
{
    int32_t robots;
    int32_t materials;
    int32_t links;
    int32_t bodies;
    std::array<int32_t, 4> shapes;
    int32_t joints;
    int32_t limited;
    int32_t finishes;

    bool operator==(const tally &) const = default;
};

constexpr tally fixture{ .robots = 1, .materials = 1, .links = 3, .bodies = 1, .shapes = { 0, 1, 1, 1 }, .joints = 2, .limited = 1, .finishes = 1 };

struct shape_index
{
    std::size_t operator()(const meios::mesh<double> &) const { return 0; }
    std::size_t operator()(const meios::box<double> &) const { return 1; }
    std::size_t operator()(const meios::cylinder<double> &) const { return 2; }
    std::size_t operator()(const meios::sphere<double> &) const { return 3; }
};

bool spans(const meios::joint_limits<double> &limits)
{
    return limits.lower < limits.upper && limits.effort > 0.0 && limits.velocity > 0.0;
}

class frozen_sink
{
public:
    frozen_sink()
            : m_seen()
    {
    }

    void on_robot(const meios::robot_info &robot)
    {
        m_seen.robots += robot.name == "frozen" && robot.version != "" ? 1 : 0;
    }

    void on_material(const meios::material<double> &mat)
    {
        m_seen.materials += mat.name.empty() ? 0 : 1;
    }

    void on_link(const meios::link<double> &node)
    {
        m_seen.links += node.name.empty() ? 0 : 1;
        m_seen.bodies += node.body ? 1 : 0;
        for(const meios::visual<double> &vis : node.visuals)
            ++m_seen.shapes[std::visit(shape_index{}, vis.geom.shape)];
        for(const meios::collision<double> &hull : node.collisions)
            ++m_seen.shapes[std::visit(shape_index{}, hull.geom.shape)];
    }

    void on_joint(const meios::joint<double> &edge)
    {
        m_seen.joints += !edge.parent.empty() && !edge.child.empty() && edge.origin.translation.z > 0.0 ? 1 : 0;
        if(edge.kind == meios::joint_kind::revolute && edge.axis.z == 1.0 && edge.limits && spans(*edge.limits))
            ++m_seen.limited;
    }

    void finish()
    {
        ++m_seen.finishes;
    }

    const tally &seen() const
    {
        return m_seen;
    }

private:
    tally m_seen;
};

static_assert(meios::model_sink<frozen_sink>);

bool matches(std::string_view driver, const tally &seen)
{
    if(seen == fixture)
        return true;
    std::cerr << "frozen consumer: " << driver << " delivered " << seen.robots << " robot, " << seen.materials
              << " materials, " << seen.links << " links, " << seen.bodies << " bodies, shapes " << seen.shapes[0] << ' '
              << seen.shapes[1] << ' ' << seen.shapes[2] << ' ' << seen.shapes[3] << ", " << seen.joints << " joints, "
              << seen.limited << " limited, " << seen.finishes << " finish\n";
    return false;
}

bool through_load_into(const meios::load_options &opts, meios::log_sink &log)
{
    frozen_sink quiet;
    frozen_sink logged;
    meios::load_into(MEIOS_FROZEN_FIXTURE, opts, quiet);
    meios::load_into(MEIOS_FROZEN_FIXTURE, opts, logged, log);
    const bool quiet_ok = matches("load_into", quiet.seen());
    return matches("load_into with a log", logged.seen()) && quiet_ok;
}

bool through_replay(const meios::model<double> &robot, meios::log_sink &log)
{
    frozen_sink direct;
    frozen_sink from_tree;
    meios::pod_recorder<meios::tree<double>> recorder(log, meios::topology_policy::fail);
    meios::replay(robot, direct);
    meios::replay(robot, recorder);
    meios::replay(recorder.result(), from_tree);
    const bool direct_ok = matches("replay of a model", direct.seen());
    return matches("replay of a tree", from_tree.seen()) && direct_ok;
}

bool through_world_recorder(const meios::model<double> &robot, meios::log_sink &log)
{
    meios::world_recorder world(log, meios::topology_policy::fail);
    meios::replay(robot, world);
    if(!world.ok())
        std::cerr << "frozen consumer: world_recorder refused the replayed model\n";
    return world.ok();
}

bool through_flatten(const meios::model<double> &robot, meios::log_sink &log)
{
    std::ostringstream text;
    const meios::emit_result flat = meios::flatten(robot, text, log);
    if(flat.status == meios::emit_status::ok && text.str().find("<robot") != std::string::npos)
        return true;
    std::cerr << "frozen consumer: flatten returned " << meios::to_string(flat.status) << " and wrote no robot\n";
    return false;
}

bool through_built_records()
{
    meios::joint_limits<double> limits{};
    limits.lower    = -1.0;
    limits.upper    = 1.0;
    limits.effort   = 5.0;
    limits.velocity = 2.0;
    meios::link<double> extra{};
    extra.name = "extra";
    extra.body.emplace();
    frozen_sink sink;
    sink.on_link(extra);
    if(sink.seen().links == 1 && sink.seen().bodies == 1 && spans(limits))
        return true;
    std::cerr << "frozen consumer: a link and limits built by member assignment read back wrong\n";
    return false;
}

}

void parse_into_frozen_sink(meios::basic_parser<meios::urdf_reader> &parser)
{
    frozen_sink sink;
    parser.parse("<robot name=\"frozen\"/>", sink);
}

int main()
{
    const meios::load_options opts;
    meios::log_sink log;
    const meios::expected<meios::load_result, meios::load_error> loaded = meios::load(MEIOS_FROZEN_FIXTURE, opts, log);
    if(!loaded)
    {
        std::cerr << "frozen consumer: the fixture did not load\n";
        return 1;
    }
    const bool delivered = through_load_into(opts, log) && through_replay(loaded->robot, log);
    const bool recorded  = through_world_recorder(loaded->robot, log) && through_flatten(loaded->robot, log);
    return delivered && recorded && through_built_records() ? 0 : 1;
}
