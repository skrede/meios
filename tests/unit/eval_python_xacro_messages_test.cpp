#include "eval_python_helper_fixture.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <sstream>
#include <algorithm>

using helper_probe::link_of;
using helper_probe::load;
using helper_probe::refuses;
using helper_probe::renders;

namespace
{

std::vector<helper_probe::record> heard(const std::string &body)
{
    helper_probe::loaded got = load(body);
    REQUIRE(got.out.has_value());
    return std::move(got.records);
}

}

TEST_CASE("xacro.message yields nothing and logs its text at the expression's line under the python evaluator", "[eval_python][helper][message]")
{
    CHECK(renders("xacro.message('hi')", ""));
    const std::vector<helper_probe::record> records = heard(link_of("xacro.message('hi', 2, 3.5, None, True)"));
    REQUIRE(records.size() == 1);
    CHECK(records[0].lvl == meios::level::info);
    CHECK(records[0].message == "hi 2 3.5 None True");
    CHECK(records[0].where.line == 3);
}

TEST_CASE("xacro.warning and xacro.error log a warning and let the document render under the python evaluator", "[eval_python][helper][message]")
{
    CHECK(renders("xacro.warning('w')", ""));
    CHECK(renders("xacro.error('e')", ""));
    const std::vector<helper_probe::record> records = heard(link_of("xacro.warning('w')") + link_of("xacro.error(msg='e')"));
    REQUIRE(records.size() == 2);
    CHECK((records[0].lvl == meios::level::warn && records[0].message == "w"));
    CHECK((records[1].lvl == meios::level::warn && records[1].message == "e"));
}

TEST_CASE("xacro.print_location logs a record naming the document under the python evaluator", "[eval_python][helper][message]")
{
    CHECK(renders("xacro.print_location()", ""));
    const std::vector<helper_probe::record> records = heard(link_of("xacro.print_location()"));
    REQUIRE(records.size() == 1);
    CHECK(records[0].lvl == meios::level::info);
    CHECK(records[0].where.line == 3);
    CHECK(records[0].message.find((helper_probe::beside() / "d.xacro").generic_string()) != std::string::npos);
}

TEST_CASE("a message holding a line break stays one escaped record under the python evaluator", "[eval_python][helper][message]")
{
    std::ostringstream stream;
    meios::log_sink_s sink(stream);
    REQUIRE(helper_probe::expanded("<xacro:property name=\"t\" value=\"a&#10;b\"/>" + link_of("xacro.message(t)"), sink).has_value());
    const std::string written = stream.str();
    CHECK(std::ranges::count(written, '\n') == 1);
    CHECK(written.find("a\\nb") != std::string::npos);
}

TEST_CASE("the message helpers refuse a call xacro cannot make under the python evaluator", "[eval_python][helper][message]")
{
    CHECK(refuses("xacro.message()"));
    CHECK(refuses("xacro.message('a', msg='b')"));
    CHECK(refuses("xacro.message('a', color=dict(a=1))"));
    CHECK(refuses("xacro.message('a', x=1, x=2)"));
    CHECK(refuses("xacro.message(x=1, 'a')"));
    CHECK(refuses("xacro.print_location(1)"));
    CHECK(refuses("xacro.print_location(x=1)"));
    CHECK(renders("xacro.message('a', color='red', anything=1)", ""));
}

TEST_CASE("xacro.fatal refuses the document at its line with the author's text under the python evaluator", "[eval_python][helper][fatal]")
{
    const helper_probe::loaded got = load(link_of("xacro.fatal('stop', 2)"));
    REQUIRE_FALSE(got.out.has_value());
    CHECK(got.out.error().code == meios::diagnostic_code::expression_error);
    CHECK(got.out.error().message.find("stop 2") != std::string::npos);
    CHECK(got.out.error().loc.line == 3);
    CHECK(helper_probe::errors(got) == 1);
    CHECK(refuses("xacro.fatal()"));
    CHECK(refuses("xacro.fatal('a', x=1)"));
    CHECK(renders("'a' if True else xacro.fatal('never')", "a"));
}
