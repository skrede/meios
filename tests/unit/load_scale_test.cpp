#include <meios/io.h>
#include <meios/urdf.h>
#include <meios/model.h>
#include <meios/xacro.h>

#include <catch2/catch_test_macros.hpp>

#include <ctime>
#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <algorithm>
#include <functional>

namespace
{

constexpr std::size_t elements     = 60;
constexpr std::size_t expressions  = 8000;
constexpr std::int32_t moved_lines = 20000;

struct recorder
{
    std::vector<meios::source_location> &places;

    void operator()(meios::level, const std::string &)
    {
    }

    void operator()(meios::level, const meios::source_location &at, const std::string &)
    {
        places.push_back(at);
    }

    void operator()(meios::level, meios::diagnostic_code, const meios::source_location &at, const std::string &)
    {
        places.push_back(at);
    }
};

std::string repeated(std::size_t count, const std::function<std::string(const std::string &)> &one)
{
    std::string out;
    for(std::size_t at = 0; at < count; ++at)
        out += one(std::to_string(at));
    return out;
}

std::string robot(const std::string &body)
{
    return "<robot name=\"r\" xmlns:xacro=\"http://www.ros.org/wiki/xacro\">\n" + body + "</robot>\n";
}

std::string long_comment()
{
    std::string out = "<!--";
    for(std::int32_t line = 0; line < moved_lines - 1; ++line)
        out += std::string(70, 'c') + '\n';
    return out + "-->\n";
}

std::string urdf_element(const std::string &number)
{
    const std::string box = "<geometry><box size=\"1 1 1\"/></geometry>";
    return "<link name=\"l" + number + "\" hue=\"1\" hue=\"2\">\n"
           "  <bogus>a<!-- between -->b</bogus>\n"
           "  <inertial><mass value=\"1\"/><inertia ixx=\"1\" ixy=\"0\" ixz=\"0\" iyy=\"1\" iyz=\"0\" izz=\"1\"/></inertial>\n"
           "  <visual>" + box + "<material name=\"m" + number + "\"><color rgba=\"1 0 0 1\"/></material></visual>\n"
           "  <visual>" + box + "<material name=\"absent\"/></visual>\n"
           "  <collision xmlns=\"urn:other\">" + box + "</collision>\n"
           "</link>\n"
           "<joint name=\"j" + number + "\" type=\"continuous\"><parent link=\"l0\"/><child link=\"l" + number + "\"/><axis xyz=\"0 0 0\"/></joint>\n";
}

std::string xacro_element(const std::string &number)
{
    return "<xacro:part name=\"l" + number + "\"><geometry><box size=\"${half} ${half} 1\"/></geometry></xacro:part>\n"
           "<xacro:if value=\"${half == 0.5}\"><joint name=\"j${half}\" note=\"a ${tuple(1)}\"/></xacro:if>\n";
}

std::vector<meios::source_location> parsed_places(const std::string &document)
{
    std::vector<meios::source_location> places;
    meios::log_sink_f log{recorder{places}};
    meios::source_stack sources;
    meios::core_evaluator evaluator;
    meios::parse_context context{sources, evaluator, log, meios::missing_asset::warn, meios::topology_policy::skip, meios::material_policy::warn, meios::strictness::warn, "r.urdf"};
    meios::pod_recorder<meios::tree<double>> records(log, meios::topology_policy::skip);
    meios::basic_parser<meios::urdf_reader> parser(context);
    parser.parse(document, records);
    const meios::tree<double> &read = records.result();
    for(const meios::link<double> &one : read.links)
        places.push_back(one.origin_loc.value());
    for(const meios::joint<double> &one : read.joints)
        places.push_back(one.origin_loc.value());
    return places;
}

std::vector<meios::source_location> expanded_places(const std::string &document)
{
    std::vector<meios::source_location> places;
    meios::log_sink_f log{recorder{places}};
    meios::source_stack sources;
    meios::eval_scope scope;
    REQUIRE(meios::expand(document, scope, sources, "r.xacro", meios::expansion_limits{}, meios::eval_policy::warn, {}, log).has_value());
    return places;
}

double seconds(const std::function<void()> &work)
{
    const std::clock_t began = std::clock();
    work();
    return static_cast<double>(std::clock() - began) / CLOCKS_PER_SEC;
}

// Both sides run in this process, so the machine, the build type and a sanitizer weigh on both alike.
bool keeps_pace(const std::function<void()> &work, const std::function<void()> &reference)
{
    std::string measured;
    for(std::int32_t attempt = 0; attempt < 3; ++attempt)
    {
        const double expected = std::max(seconds(reference), 0.01);
        const double took     = seconds(work);
        if(took <= 10 * expected)
            return true;
        measured += std::to_string(took) + " s against " + std::to_string(expected) + " s, a ratio of " + std::to_string(took / expected) + '\n';
    }
    UNSCOPED_INFO(measured);
    return false;
}

void check_moved(const std::vector<meios::source_location> &early, const std::vector<meios::source_location> &late)
{
    REQUIRE(early.size() >= elements);
    REQUIRE(late.size() == early.size());
    std::size_t moved = 0;
    for(std::size_t at = 0; at < early.size(); ++at)
        if(early[at].line > 1 && late[at].line == early[at].line + moved_lines && late[at].column == early[at].column)
            ++moved;
    CHECK(moved == early.size());
}

}

TEST_CASE("a URDF element far into the document costs no more to load", "[load][scale]")
{
    const std::string body  = repeated(elements, urdf_element);
    const std::string early = robot("\n" + body + long_comment());
    const std::string late  = robot("\n" + long_comment() + body);
    std::vector<meios::source_location> early_places;
    std::vector<meios::source_location> late_places;

    CHECK(keeps_pace([&] { late_places = parsed_places(late); }, [&] { early_places = parsed_places(early); }));
    check_moved(early_places, late_places);
}

TEST_CASE("a xacro element far into the document costs no more to expand", "[load][scale]")
{
    const std::string body = "<xacro:property name=\"half\" value=\"${1 / 2}\"/>\n"
                             "<xacro:macro name=\"part\" params=\"name *shape\"><link name=\"${name}\"><visual><xacro:insert_block name=\"shape\"/></visual></link></xacro:macro>\n" +
            repeated(elements, xacro_element);
    const std::string early = robot("\n" + body + long_comment());
    const std::string late  = robot("\n" + long_comment() + body);
    std::vector<meios::source_location> early_places;
    std::vector<meios::source_location> late_places;

    CHECK(keeps_pace([&] { late_places = expanded_places(late); }, [&] { early_places = expanded_places(early); }));
    check_moved(early_places, late_places);
}

TEST_CASE("an expression in a long attribute costs no more than in the text of an element", "[load][scale]")
{
    const std::string property  = "<xacro:property name=\"w\" value=\"1\"/>";
    const std::string many      = repeated(expressions, [](const std::string &) { return "${w}"; });
    const std::string attribute = robot(property + "<note text=\"" + many + "\"/>");
    const std::string text      = robot(property + "<note>" + many + "</note>");

    CHECK(keeps_pace([&] { expanded_places(attribute); }, [&] { expanded_places(text); }));
}

TEST_CASE("an expression in a tag of many attributes costs no more than beside them", "[load][scale]")
{
    const std::string property = "<xacro:property name=\"w\" value=\"1\"/>";
    const std::string many     = repeated(expressions, [](const std::string &) { return "${w}"; });
    const std::string inside   = robot(property + "<note" + repeated(expressions, [](const std::string &number) { return " a" + number + "=\"${w}\""; }) + "/>");
    const std::string beside   = robot(property + "<note" + repeated(expressions, [](const std::string &number) { return " a" + number + "=\"1\""; }) + ">" + many + "</note>");

    CHECK(keeps_pace([&] { expanded_places(inside); }, [&] { expanded_places(beside); }));
}
