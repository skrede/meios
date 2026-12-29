#include "sdf_refused.h"
#include "sdf_axis_fixture.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

using meios::diagnostic_code;

namespace
{

using motion = meios::dynamics<double>;

struct term
{
    std::string name;
    double motion::*value;
};

const std::vector<term> terms = {
        {"damping", &motion::damping},
        {"friction", &motion::friction},
        {"spring_stiffness", &motion::spring_stiffness},
        {"spring_reference", &motion::spring_reference},
};

}

TEST_CASE("each term of the dynamics arrives alone, and the others are zero", "[sdf][dynamics]")
{
    CHECK_FALSE(only_joint(in_axis("")).dyn);
    for(const std::string body : {"", "<damping/>", "<spring_stiffness> </spring_stiffness>"})
        for(const term &one : terms)
            CHECK(only_joint(in_axis(element("dynamics", body))).dyn.value().*one.value == 0.0);
    for(const std::string &type : moving_types)
        for(const term &written : terms)
        {
            const motion found = only_joint(in_axis(element("dynamics", element(written.name, "-2.5")), type)).dyn.value();
            for(const term &one : terms)
                CHECK(found.*one.value == (one.name == written.name ? -2.5 : 0.0));
        }
}

TEST_CASE("a term of the dynamics that cannot be read is refused at its element, infinity too", "[sdf][dynamics]")
{
    for(const term &one : terms)
    {
        const auto written = [&one](const std::string &text) { return in_axis("<dynamics>\n" + element(one.name, text) + "</dynamics>"); };
        for(const std::string &text : unreadable)
            check_refused(written(text), diagnostic_code::invalid_number, one.name);
        for(const std::string text : {"inf", "-inf"})
            check_refused(written(text), diagnostic_code::invalid_number, one.name);
        check_refused(written("1 2"), diagnostic_code::vector_arity, one.name);
    }
}

TEST_CASE("every fault of an axis is named", "[sdf][dynamics]")
{
    const sdf_reading out = read_sdf(in_joint("<axis><limit><lower>x</lower><effort>nan</effort></limit><dynamics><friction>y</friction></dynamics></axis><pose>1</pose>", "revolute"));
    CHECK(out.sink.calls.empty());
    CHECK(out.records.size() == 5);
    CHECK(coded(out, diagnostic_code::missing_axis) == 1);
    CHECK(coded(out, diagnostic_code::invalid_number) == 3);
    CHECK(coded(out, diagnostic_code::malformed_pose) == 1);
}
