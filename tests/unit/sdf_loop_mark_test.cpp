#include "sdf_fixture.h"
#include "sdf_joint_text.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <algorithm>
#include <filesystem>

using meios::diagnostic_code;

namespace
{

std::string four_bar(const names &marked)
{
    std::ifstream in(std::filesystem::path(MEIOS_SDF_FIXTURE_DIR) / "four_bar" / "four_bar.sdf", std::ios::binary);
    REQUIRE(in);
    return with_marks(std::string(std::istreambuf_iterator<char>(in), {}), marked);
}

// Holds that the model arrives whole, with a warning at the mark of each of the joints and no other record.
names closing(const std::string &text, const names &without_effect)
{
    const sdf_reading out = read_sdf(text);
    CHECK(out.claims == meios::all_claims);
    CHECK(lines_of(out) == mark_lines(text, without_effect));
    names loops;
    for(const meios::loop_constraint<double> &one : out.sink.loops)
        loops.push_back(one.joint);
    CHECK(std::ranges::count(out.sink.joints, true, &meios::joint<double>::closes_loop) == std::ssize(loops));
    for(const std::string &one : without_effect)
        CHECK(coded(out, diagnostic_code::extension_ignored, "the mark <must_be_loop_joint> of <joint name='" + one + "'> cuts no loop: the joint holds its child link") == 1);
    return loops;
}

std::string valued(const std::string &value, const std::string &type = "fixed")
{
    return in_model(link_text("a") + link_text("b") + on_one_line("ab", "a", "b", type, "\n<physics><simbody>\n<must_be_loop_joint>" + value + "</must_be_loop_joint></simbody></physics>") +
                    on_one_line("ab2", "a", "b"));
}

}

TEST_CASE("the marked joint of a four-bar linkage closes its loop, wherever it stands", "[sdf][loop]")
{
    CHECK(closing(four_bar({}), {}) == names{"coupler_rocker"});
    CHECK(closing(four_bar({"coupler_rocker"}), {}) == names{"coupler_rocker"});
    CHECK(closing(four_bar({"world_rocker"}), {}) == names{"world_rocker"});
    const sdf_reading out = read_sdf(four_bar({"world_rocker"}));
    const auto holder     = std::ranges::find_if(out.sink.joints, [](const meios::joint<double> &one) { return one.child == "rocker" && !one.closes_loop; });
    REQUIRE(holder != out.sink.joints.end());
    CHECK((holder->name == "coupler_rocker" && holder->parent == "coupler"));
}

TEST_CASE("a mark without a loop to cut warns, and its joint stays an ordinary one", "[sdf][loop]")
{
    CHECK(closing(four_bar({"world_ground_weld"}), {"world_ground_weld"}) == names{"coupler_rocker"});
    CHECK(closing(four_bar({"world_ground_weld", "world_driver", "world_rocker", "driver_coupler", "coupler_rocker"}),
                  {"world_ground_weld", "world_driver", "world_rocker", "driver_coupler"}) == names{"coupler_rocker"});
    CHECK(closing(with_marks(joined("ab bc"), {"bc"}), {"bc"}).empty());
}

TEST_CASE("of two marked joints in one loop the first that finds its links joined closes it, and the other one warns", "[sdf][loop]")
{
    CHECK(closing(four_bar({"world_rocker", "coupler_rocker"}), {"world_rocker"}) == names{"coupler_rocker"});
    CHECK(closing(with_marks(joined("ab bc ca"), {"ab", "bc"}), {"ab"}) == names{"bc"});
    CHECK(closing(with_marks(joined("ab1 ab2 ab3"), {"ab1", "ab3"}), {}) == names{"ab1", "ab3"});
}

TEST_CASE("a mark on a joint that its link cannot do without warns, and the loop is cut elsewhere", "[sdf][loop]")
{
    CHECK(closing(four_bar({"driver_coupler"}), {"driver_coupler"}) == names{"coupler_rocker"});
    CHECK(closing(four_bar({"world_driver"}), {"world_driver"}) == names{"coupler_rocker"});
    CHECK(closing(with_marks(joined("cd1 cd2 ac1 ac2 ad"), {"ac1", "ac2"}), {"ac1"}) == names{"cd1", "cd2", "ac2"});
}

TEST_CASE("a mark that can be honored is, beside one that cannot and in a ring that is entered late", "[sdf][loop]")
{
    CHECK(closing(with_marks(joined("ab ac bc cd bd"), {"ab", "bc"}), {"ab"}) == names{"bc", "bd"});
    CHECK(closing(with_marks(joined("ab bc ca xb"), {"ab"}), {}) == names{"ab"});
    CHECK(closing(with_marks(joined("ab bc ca xb"), {"xb"}), {"xb"}) == names{"ab"});
    CHECK(closing(with_marks(joined("pq qp px rx rq"), {"rx", "rq"}), {"rq"}) == names{"pq", "rx"});
}

TEST_CASE("a refused document has no word on a mark without effect", "[sdf][loop]")
{
    const sdf_reading parents = read_sdf(with_marks(joined("ab cb cd"), {"cd"}));
    CHECK((parents.records.size() == 1 && coded(parents, diagnostic_code::multiple_parents) == 1));
    const std::string far  = "<pose>1e308 0 0 0 0 0</pose>";
    const sdf_reading away = read_sdf(with_marks(in_model(far + link_text("a") + link_text("b", far) + on_one_line("ab", "a", "b") + on_one_line("wa", "world", "b", "fixed", far)), {"ab"}));
    CHECK(away.sink.calls.empty());
    CHECK(away.errors > 0);
    CHECK(coded(away, diagnostic_code::extension_ignored) == 0);
}

TEST_CASE("the value of a mark is read as every truth value is", "[sdf][loop]")
{
    for(const std::string value : {"true", "TRUE", "1", " true ", "<!-- first -->true"})
        CHECK(closing(valued(value), {}) == names{"ab"});
    for(const std::string value : {"false", "False", "0", "", "  "})
        CHECK(closing(valued(value), {}) == names{"ab2"});
    CHECK(closing(with_marks(joined("ab ab2"), {"ab"}, "<physics/>"), {}) == names{"ab2"});
}

TEST_CASE("a mark that is neither true nor false refuses in a joint of every type", "[sdf][loop]")
{
    for(const std::string type : {"fixed", "ball", "revolute", "hinge"})
        for(const std::string value : {"yes", "2", "tr<sim:x/>ue"})
        {
            CAPTURE(type, value);
            const sdf_reading out = read_sdf(valued(value, type));
            CHECK(out.sink.calls.empty());
            REQUIRE(coded(out, diagnostic_code::unsupported_construct, "<must_be_loop_joint>") == 1);
            CHECK(std::ranges::find(out.records, diagnostic_code::unsupported_construct, &meios::captured_diagnostic::code)->loc.line == 3);
        }
    CHECK(coded(read_sdf(valued("yes")), diagnostic_code::unsupported_construct, "the <must_be_loop_joint> of <joint name='ab'> is neither true nor false") == 1);
    const std::string twice = "true</must_be_loop_joint><must_be_loop_joint>true";
    CHECK(coded(read_sdf(valued(twice)), diagnostic_code::unsupported_construct, "is written twice") == 1);
}

TEST_CASE("what else stands in the physics of a joint is carried by itself", "[sdf][loop]")
{
    const std::string mark = "<simbody sim:b=\"1\"><must_be_loop_joint sim:c=\"1\">false</must_be_loop_joint></simbody>";
    const sdf_reading out  = read_sdf(in_joint("<physics sim:a=\"1\">" + mark + "<provide_feedback>true</provide_feedback><ode><cfm_damping>1</cfm_damping></ode></physics>"));
    CHECK((out.records.size() == 2 && coded(out, diagnostic_code::unsupported_element) == 2));
    CHECK(placed(out) ==
          names{"a @ joint:elbow:0:physics", "b @ joint:elbow:0:physics/simbody", "c @ joint:elbow:0:physics/simbody/must_be_loop_joint", "provide_feedback @ joint:elbow:0:physics",
                "ode @ joint:elbow:0:physics"});
    CHECK(read_sdf(with_marks(joined("ab ab2"), {"ab"})).sink.extensions.empty());
}

TEST_CASE("each of many marks that cannot be honored warns at its line", "[sdf][loop]")
{
    std::string joints = on_one_line("last", "hub", "z");
    for(std::size_t at = 0; at < many; ++at)
    {
        const std::string held = "x" + std::to_string(at);
        joints += on_one_line("from_" + held, held, "z") + '\n' + on_one_line("to_" + held, "hub", held, "fixed", loop_mark);
    }
    const sdf_reading out = read_sdf(in_model(link_text("hub") + link_text("z") + numbered("x", many) + joints));
    CHECK(out.claims == meios::all_claims);
    CHECK(coded(out, diagnostic_code::extension_ignored, "cuts no loop") == many);
    CHECK(out.sink.loops.size() == many);
    std::vector<std::int32_t> expected(many);
    std::ranges::generate(expected, [line = 2]() mutable { return line++; });
    CHECK(lines_of(out) == expected);
}
