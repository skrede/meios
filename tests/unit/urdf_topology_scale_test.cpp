#include "urdf_topology_fixture.h"

#include <meios/model.h>

#include <meios/model/topology.h>

#include <meios/diagnostic/diagnostic_code.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <numeric>
#include <algorithm>

using meios::diagnostic_code;

namespace
{

constexpr std::size_t many = 100000;

std::string named(std::size_t number)
{
    return "n" + std::to_string(number);
}

meios::link<double> placed(std::size_t number)
{
    meios::link<double> made{};
    made.name = named(number);
    return made;
}

meios::joint<double> holding(std::size_t parent, std::size_t child)
{
    meios::joint<double> made{};
    made.name   = "j" + std::to_string(child);
    made.parent = named(parent);
    made.child  = named(child);
    return made;
}

std::vector<int> counted_from(int first, std::size_t count)
{
    std::vector<int> numbers(count);
    std::iota(numbers.begin(), numbers.end(), first);
    return numbers;
}

}

TEST_CASE("a long chain written from its end to its root is ordered from the root", "[urdf][topology]")
{
    meios::tree<double> robot;
    for(std::size_t i = 0; i < many; ++i)
        robot.links.push_back(placed(many - 1 - i));
    for(std::size_t i = many - 1; i > 0; --i)
        robot.joints.push_back(holding(i - 1, i));

    std::vector<entry> entries;
    const meios::topology_result result = reconstruct(robot, entries, meios::topology_policy::fail);

    std::vector<int> from_the_root = counted_from(0, many);
    std::reverse(from_the_root.begin(), from_the_root.end());
    CHECK(result.ok);
    CHECK(entries.empty());
    CHECK(result.topo.roots == std::vector<int>{static_cast<int>(many) - 1});
    CHECK((result.topo.order == from_the_root));
}

TEST_CASE("the many children of one link are ordered as the links are", "[urdf][topology]")
{
    meios::tree<double> robot;
    for(std::size_t i = 0; i < many; ++i)
        robot.links.push_back(placed(i));
    for(std::size_t i = many - 1; i > 0; --i)
        robot.joints.push_back(holding(0, i));

    std::vector<entry> entries;
    const meios::topology_result result = reconstruct(robot, entries, meios::topology_policy::fail);

    CHECK(result.ok);
    CHECK(entries.empty());
    CHECK(result.topo.roots == std::vector<int>{0});
    CHECK((result.topo.order == counted_from(0, many)));
}

TEST_CASE("each link of a long cycle and of its long tail is reported once, in the order of the links", "[urdf][topology]")
{
    constexpr std::size_t ring = many / 2;
    meios::tree<double> robot;
    std::vector<std::string> expected{"no root link; the graph has a cycle"};
    for(std::size_t i = 0; i < many; ++i)
    {
        robot.links.push_back(placed(i));
        robot.joints.push_back(holding(i == 0 ? ring - 1 : i - 1, i));
        expected.push_back("link '" + named(i) + "' lies on a cycle");
    }

    std::vector<entry> entries;
    const meios::topology_result result = reconstruct(robot, entries, meios::topology_policy::fail);

    std::vector<std::string> reported;
    for(const entry &one : entries)
        reported.push_back(one.msg);
    CHECK_FALSE(result.ok);
    CHECK((reported == expected));
    CHECK(entries.front().code == diagnostic_code::no_root_cycle);
    CHECK(std::all_of(entries.begin() + 1, entries.end(), [](const entry &one) { return one.code == diagnostic_code::link_on_cycle; }));
    CHECK(result.topo.order.empty());
}
