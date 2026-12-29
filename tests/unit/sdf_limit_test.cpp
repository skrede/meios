#include "sdf_refused.h"
#include "sdf_axis_fixture.h"

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <limits>
#include <string>
#include <vector>
#include <utility>

using meios::diagnostic_code;

namespace
{

using limits = meios::joint_limits<double>;

constexpr double infinity = std::numeric_limits<double>::infinity();

struct bound
{
    std::string name;
    double unbounded;
    double limits::*value;
    bool limits::*defaulted;
};

const std::vector<bound> bounds = {
        {"lower", -infinity, &limits::lower, &limits::lower_defaulted},
        {"upper", infinity, &limits::upper, &limits::upper_defaulted},
        {"effort", infinity, &limits::effort, &limits::effort_defaulted},
        {"velocity", infinity, &limits::velocity, &limits::velocity_defaulted},
};

std::string of_version(std::string text, const std::string &version)
{
    return text.replace(text.find("1.12"), 4, version);
}

limits read_limits(const std::string &limit, const std::string &type = "revolute")
{
    return *only_joint(in_axis("<limit>" + limit + "</limit>", type)).limits;
}

// Every bound but the one named is the infinite one, with its flag.
void check_others(const limits &found, const std::string &written)
{
    for(const bound &one : bounds)
        if(one.name != written)
            CHECK((found.*one.value == one.unbounded && found.*one.defaulted));
}

void check_bound(const std::string &type, const bound &one, const std::string &text, double expected)
{
    CAPTURE(type, one.name, text);
    const limits found = read_limits(element(one.name, text), type);
    CHECK(found.*one.value == expected);
    CHECK_FALSE(found.*one.defaulted);
    check_others(found, one.name);
}

}

TEST_CASE("a bound that is not written is infinite and says so", "[sdf][limit]")
{
    for(const std::string &type : moving_types)
    {
        check_others(*only_joint(in_axis("", type)).limits, {});
        check_others(read_limits("", type), {});
        for(const bound &one : bounds)
            for(const std::string text : {"", " ", "<!-- 1 -->"})
                check_others(read_limits(element(one.name, text), type), {});
    }
}

TEST_CASE("a written bound arrives as itself, an infinite one too", "[sdf][limit]")
{
    for(const std::string &type : moving_types)
        for(const bound &one : bounds)
        {
            check_bound(type, one, "0", 0.0);
            check_bound(type, one, " +2.5 ", 2.5);
            check_bound(type, one, "1e16", 1e16);
            check_bound(type, one, "inf", infinity);
            check_bound(type, one, "+inf", infinity);
            check_bound(type, one, "iNf", infinity);
            check_bound(type, one, "Infinity", infinity);
        }
}

TEST_CASE("a negative position is a bound, and a negative effort or velocity is none", "[sdf][limit]")
{
    for(const std::string &type : moving_types)
        for(const bound &one : bounds)
            for(const double number : {-1.0, -0.25, -infinity})
            {
                const bool position = one.name == "lower" || one.name == "upper";
                check_bound(type, one, std::isinf(number) ? "-inf" : std::to_string(number), position ? number : infinity);
            }
}

TEST_CASE("a document that writes the infinite bounds differs from one that does not by the flags alone", "[sdf][limit]")
{
    const limits written = read_limits("<lower>-inf</lower><upper>inf</upper><effort>inf</effort><velocity>inf</velocity>");
    const limits absent  = read_limits("");
    for(const bound &one : bounds)
    {
        CHECK(written.*one.value == absent.*one.value);
        CHECK((!(written.*one.defaulted) && absent.*one.defaulted));
    }
}

TEST_CASE("every version read gives the same limits", "[sdf][limit]")
{
    for(const std::string version : {"1.8", "1.9", "1.10", "1.11", "1.12"})
    {
        CAPTURE(version);
        for(const std::string body : {"", "<limit/>"})
            check_others(*only_joint(of_version(in_axis(body), version)).limits, {});
        const limits found = *only_joint(of_version(in_axis("<limit><lower>-1e16</lower><effort>-1</effort></limit>"), version)).limits;
        CHECK((found.lower == -1e16 && found.effort == infinity));
        CHECK_FALSE((found.lower_defaulted || found.effort_defaulted));
    }
}

TEST_CASE("bounds that meet, nearly meet or are the wrong way round arrive as written", "[sdf][limit]")
{
    const std::string next = "0.50000000000000011102230246251565404236316680908203125";
    for(const std::string &type : moving_types)
        for(const auto &[lower, upper] : std::vector<std::pair<std::string, std::string>>{{"0.5", "0.5"}, {"0.5", next}, {next, "0.5"}, {"1", "-1"}, {"inf", "-inf"}})
        {
            const limits found = read_limits(element("lower", lower) + element("upper", upper), type);
            CHECK((found.lower == std::stod(lower) && found.upper == std::stod(upper)));
            const limits turned = read_limits(element("velocity", "3") + element("upper", upper) + element("effort", "4") + element("lower", lower), type);
            CHECK((turned.lower == found.lower && turned.upper == found.upper && turned.velocity == 3.0 && turned.effort == 4.0));
        }
    REQUIRE(std::stod(next) == std::nextafter(0.5, 1.0));
}

TEST_CASE("a bound that cannot be read is refused at its element, and never taken for none", "[sdf][limit]")
{
    for(const bound &one : bounds)
    {
        const auto written = [&one](const std::string &text) { return in_axis("<limit>\n" + element(one.name, text) + "</limit>"); };
        for(const std::string &text : unreadable)
            check_refused(written(text), diagnostic_code::invalid_number, one.name);
        check_refused(written("in<?x?>f"), diagnostic_code::invalid_number, one.name);
        for(const std::string text : {"1 2", "inf inf"})
            check_refused(written(text), diagnostic_code::vector_arity, one.name);
    }
}
