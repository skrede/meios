#include "../unit/sdf_fixture.h"
#include "../unit/sdf_joint_text.h"

#include <catch2/catch_test_macros.hpp>

#include <map>
#include <string>
#include <vector>
#include <cstddef>
#include <fstream>
#include <utility>
#include <iterator>
#include <algorithm>
#include <filesystem>

namespace
{

const names bar_joints = {"world_ground_weld", "world_driver", "world_rocker", "driver_coupler", "coupler_rocker"};

const std::map<std::string, std::pair<std::string, std::string>> bar_ends = {{"world_ground_weld", {"world", "ground"}},
                                                                             {"world_driver", {"ground", "driver"}},
                                                                             {"world_rocker", {"ground", "rocker"}},
                                                                             {"driver_coupler", {"driver", "coupler"}},
                                                                             {"coupler_rocker", {"coupler", "rocker"}}};

// The four-bar linkage with its joints taken out, which its text has in the order of the names above.
struct bar_text
{
    std::string rest;
    std::map<std::string, std::string> joints;

    std::string ordered(const names &order) const
    {
        std::string all;
        for(const std::string &one : order)
            all += joints.at(one) + '\n';
        return std::string(rest).insert(rest.rfind("</model>"), all);
    }
};

bar_text read_bar()
{
    std::ifstream in(std::filesystem::path(MEIOS_SDF_FIXTURE_DIR) / "four_bar" / "four_bar.sdf", std::ios::binary);
    bar_text out{std::string(std::istreambuf_iterator<char>(in), {}), {}};
    const std::string closing = "</joint>";
    for(const std::string &one : bar_joints)
    {
        const std::size_t begin = out.rest.find("<joint name=\"" + one + '"');
        REQUIRE(begin != std::string::npos);
        const std::size_t size = out.rest.find(closing, begin) + closing.size() - begin;
        out.joints.emplace(one, out.rest.substr(begin, size));
        out.rest.erase(begin, size);
    }
    return out;
}

bool keeps_ends(const sdf_recorder &sink)
{
    return sink.joints.size() == bar_ends.size() &&
            std::ranges::all_of(sink.joints, [](const meios::joint<double> &one) { return bar_ends.at(one.name) == std::pair(one.parent, one.child); });
}

// Without a mark that decides it, the later one of the two joints to the rocker closes the loop.
void check_bar(const std::string &text, const names &order, const std::string &marked)
{
    CAPTURE(order, marked);
    const sdf_reading out = read_sdf(text);
    if(marked == "world_driver" || marked == "driver_coupler")
    {
        CHECK(out.sink.calls.empty());
        CHECK((lines_of(out) == mark_lines(text, {marked}) && coded(out, meios::diagnostic_code::link_on_cycle) == 1));
        return;
    }
    const bool decides       = marked == "world_rocker" || marked == "coupler_rocker";
    const auto later         = std::find_first_of(order.rbegin(), order.rend(), bar_joints.begin() + 2, bar_joints.end(),
                                                  [](const std::string &one, const std::string &other) { return one == other && one != "driver_coupler"; });
    const std::string closed = decides ? marked : *later;
    CHECK((out.sink.loops.size() == 1 && out.sink.loops.front().joint == closed && out.sink.joints.back().name == closed));
    CHECK(std::ranges::count(out.sink.joints, true, &meios::joint<double>::closes_loop) == 1);
    CHECK(keeps_ends(out.sink));
    CHECK(out.records.size() == (marked == "world_ground_weld" ? 1U : 0U));
    CHECK(coded(out, meios::diagnostic_code::extension_ignored, "world_ground_weld") == out.records.size());
}

}

TEST_CASE("a four-bar linkage is cut by the rule in every order of its joints, with every mark", "[sdf][property]")
{
    const bar_text bar = read_bar();
    names order        = bar_joints;
    std::ranges::sort(order);
    std::size_t orders = 0;
    do
    {
        const std::string text = bar.ordered(order);
        check_bar(text, order, {});
        for(const std::string &marked : bar_joints)
            check_bar(with_marks(text, {marked}), order, marked);
        ++orders;
    } while(std::next_permutation(order.begin(), order.end()));
    CHECK(orders == 120);
}
