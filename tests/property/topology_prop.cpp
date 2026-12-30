#include "topology_reference.h"

#include <meios/model/topology.h>

#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/diagnostic_code.h>
#include <meios/diagnostic/source_location.h>
#include <meios/diagnostic/topology_policy.h>

#include <rapidcheck.h>
#include <catch2/catch_test_macros.hpp>

#include <map>
#include <string>
#include <vector>
#include <cstddef>
#include <sstream>
#include <utility>
#include <optional>

using meios::diagnostic_code;
using meios::topology_policy;

namespace
{

struct graph
{
    std::vector<meios::link<double>> links;
    std::vector<meios::joint<double>> joints;
};

struct outcome
{
    meios::topology_result result;
    std::string records;
};

// At its full size a range is drawn from evenly, however small the case is.
bool one_in(int count)
{
    return *rc::gen::resize(rc::kNominalSize, rc::gen::inRange(0, count)) == 0;
}

std::string named(int number)
{
    return "link" + std::to_string(number);
}

std::optional<meios::source_location> somewhere(std::size_t line)
{
    if(one_in(3))
        return std::nullopt;
    return meios::source_location{"robot.urdf", static_cast<int>(line), 1};
}

void add_link(graph &made, int number)
{
    meios::link<double> one{};
    one.name       = named(number);
    one.origin_loc = somewhere(1 + made.links.size());
    made.links.push_back(one);
}

void add_joint(graph &made, int parent, int child, bool closes_loop)
{
    meios::joint<double> one{};
    one.name        = "joint" + std::to_string(made.joints.size());
    one.parent      = named(parent);
    one.child       = named(child);
    one.closes_loop = closes_loop;
    one.origin_loc  = somewhere(1001 + made.joints.size());
    made.joints.push_back(one);
}

// The number after the last link names none.
void add_drawn_joint(graph &made, int links, bool downward)
{
    const int child  = downward ? *rc::gen::inRange(1, links + 1) : one_in(30) ? links : *rc::gen::inRange(0, links);
    const int parent = one_in(30) ? links : *rc::gen::inRange(0, downward ? child : links);
    add_joint(made, parent, child, one_in(8));
}

// Joints with random ends seldom make a tree or a graph without a root, so a part of the graphs is drawn to be each.
graph drawn_graph()
{
    graph made;
    const int links     = *rc::gen::inRange(1, 41);
    const bool rootless = one_in(3);
    const bool downward = !rootless && one_in(2);
    for(int i = 0; i < links; ++i)
        add_link(made, !rootless && one_in(20) ? *rc::gen::inRange(0, links) : i);
    for(int i = 0; rootless && i < links; ++i)
        add_joint(made, *rc::gen::inRange(0, links), i, false);

    const int more = *rc::gen::inRange(0, 61 - static_cast<int>(made.joints.size()));
    for(int i = 0; i < more; ++i)
        add_drawn_joint(made, links, downward);
    return made;
}

outcome rebuilt(const graph &drawn, topology_policy policy)
{
    std::ostringstream records;
    meios::log_sink_s log{records};
    const meios::topology_result result = meios::reconstruct_topology(drawn.links, drawn.joints, log, policy);
    return {result, records.str()};
}

outcome expected(const graph &drawn, topology_policy policy)
{
    std::ostringstream records;
    meios::log_sink_s log{records};
    const meios::topology_result result = topology_reference::reconstruct(drawn.links, drawn.joints, log, policy);
    return {result, records.str()};
}

void check_same(const outcome &got, const outcome &wanted)
{
    RC_ASSERT(got.result.topo.parent_of == wanted.result.topo.parent_of);
    RC_ASSERT(got.result.topo.joint_of == wanted.result.topo.joint_of);
    RC_ASSERT(got.result.topo.roots == wanted.result.topo.roots);
    RC_ASSERT(got.result.topo.order == wanted.result.topo.order);
    RC_ASSERT(got.result.ok == wanted.result.ok);
    RC_ASSERT(got.records == wanted.records);
}

void count_codes(const std::string &records, std::map<diagnostic_code, int> &raised)
{
    for(std::pair<const diagnostic_code, int> &one : raised)
    {
        const std::string code{meios::to_string(one.first)};
        const bool found = records.find("(" + code + ")") != std::string::npos;
        RC_CLASSIFY(found, code);
        one.second += found ? 1 : 0;
    }
}

}

TEST_CASE("the topology of any graph is the one that the plain algorithm gives, record by record", "[urdf][property]")
{
    std::map<diagnostic_code, int> raised{{diagnostic_code::invalid_topology, 0}, {diagnostic_code::multiple_parents, 0},
                                          {diagnostic_code::additional_root, 0},  {diagnostic_code::no_root_cycle, 0},
                                          {diagnostic_code::link_on_cycle, 0},    {diagnostic_code::unreachable_link, 0}};
    REQUIRE(rc::check("under each policy",
                      [&raised]
                      {
                          const graph drawn = drawn_graph();
                          for(const topology_policy policy : {topology_policy::fail, topology_policy::warn, topology_policy::skip})
                              check_same(rebuilt(drawn, policy), expected(drawn, policy));
                          count_codes(expected(drawn, topology_policy::fail).records, raised);
                      }));
    for(const std::pair<const diagnostic_code, int> &one : raised)
    {
        INFO(meios::to_string(one.first));
        CHECK(one.second > 0);
    }
}
