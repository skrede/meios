#include "sdf_tree.h"
#include "sdf_axis_fixture.h"
#include "sdf_mimic_fixture.h"

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <string>
#include <vector>
#include <algorithm>

namespace
{

std::vector<meios::joint<double>> joints_of(const std::string &text)
{
    CAPTURE(text);
    const sdf_reading out = read_sdf(text);
    CHECK(out.records.empty());
    CHECK(out.claims == meios::all_claims);
    return out.sink.joints;
}

meios::mimic couple_of(const std::string &text, const std::string &name = "tail")
{
    const std::vector<meios::joint<double>> all = joints_of(text);
    const auto found                            = std::ranges::find(all, name, &meios::joint<double>::name);
    REQUIRE(found != all.end());
    return found->couple.value();
}

meios::mimic folded(const std::string &multiplier, const std::string &offset, const std::string &reference)
{
    return couple_of(pair_with(following("lead", element("multiplier", multiplier) + element("offset", offset) + element("reference", reference))));
}

bool same_bits(double a, double b)
{
    return a == b && std::signbit(a) == std::signbit(b);
}

}

TEST_CASE("a reference is folded into the offset, so that the record gives what the document's formula does", "[sdf][mimic]")
{
    const meios::mimic plain = folded("2", "0.5", "0.25");
    CHECK(plain.joint == "lead");
    CHECK((plain.multiplier == 2.0 && plain.offset == 0.0));
    const meios::mimic turned = folded("-1.5", "0.1", "0.3");
    for(const double lead : {-1.0, 0.0, 0.7})
    {
        CHECK(std::abs(plain.multiplier * lead + plain.offset - (2.0 * (lead - 0.25) + 0.5)) < 1e-12);
        CHECK(std::abs(turned.multiplier * lead + turned.offset - (-1.5 * (lead - 0.3) + 0.1)) < 1e-12);
    }
}

TEST_CASE("an offset without a reference arrives bit for bit", "[sdf][mimic]")
{
    for(const std::string reference : {"", " ", "0", "-0.0"})
        for(const std::string multiplier : {"3", "-3"})
        {
            CHECK(same_bits(folded(multiplier, "0.1", reference).offset, 0.1));
            CHECK(same_bits(folded(multiplier, "-0.0", reference).offset, -0.0));
        }
    CHECK(same_bits(couple_of(pair_with(following("lead", "<offset>0.1</offset>"))).offset, 0.1));
}

TEST_CASE("a multiplier, an offset or a reference that is missing or blank is 1, 0 and 0", "[sdf][mimic]")
{
    for(const std::string body : {"", "<multiplier/><offset/><reference/>", "<multiplier> </multiplier>"})
    {
        const meios::mimic found = couple_of(pair_with(following("lead", body)));
        CHECK((found.multiplier == 1.0 && same_bits(found.offset, 0.0)));
    }
    CHECK(couple_of(pair_with(following("lead", "<reference>0.25</reference>"))).offset == -0.25);
}

TEST_CASE("a leader may move in any way, stand later in the document, and follow another joint itself", "[sdf][mimic]")
{
    for(const std::string &leader : moving_types)
        for(const std::string &follower : moving_types)
            CHECK(couple_of(hand(joint("tail", following(" lead\t"), follower) + joint("lead", "", leader))).joint == "lead");
    const std::string chain = hand(joint("tip", following("tail")) + joint("tail", following("lead")) + joint("lead", ""));
    CHECK(couple_of(chain, "tip").joint == "tail");
    CHECK(couple_of(chain, "tail").joint == "lead");
    CHECK_FALSE(joints_of(chain).back().couple);
}

TEST_CASE("joints that follow each other arrive as written", "[sdf][mimic]")
{
    const std::string ring = hand(joint("lead", following("tail")) + joint("tail", following("lead")));
    CHECK(couple_of(ring, "lead").joint == "tail");
    CHECK(couple_of(ring, "tail").joint == "lead");
}

TEST_CASE("the axis of a leader may be named, or left out", "[sdf][mimic]")
{
    for(const std::string axis : {"", " ", "axis", " axis\t"})
        CHECK(couple_of(pair_with("<mimic joint=\"lead\" axis=\"" + axis + "\"/>")).joint == "lead");
}

TEST_CASE("foreign content of a mimic keeps its place in the joint", "[sdf][mimic]")
{
    const sdf_reading out = read_sdf(pair_with("<mimic joint=\"lead\" sim:a=\"1\"><sim:b/><offset sim:c=\"1\">2</offset></mimic>"));
    CHECK(out.records.empty());
    CHECK(placed(out) == std::vector<std::string>{"a @ joint:tail:0:axis/mimic", "b @ joint:tail:0:axis/mimic", "c @ joint:tail:0:axis/mimic/offset"});
}
