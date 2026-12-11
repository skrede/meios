#include "unit_expression_probe.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <string_view>

#ifdef MEIOS_TEST_HAS_YAML

using unit_expression::load;
using unit_expression::reading;
using unit_expression::refuses_once;
using unit_expression::rendered;

TEST_CASE("a tagged quotient of a global constant converts", "[native][yaml]")
{
    CHECK(rendered("!radians pi/2") == "1.5707963267948966");
}

TEST_CASE("a tagged hexadecimal integer converts by the degree constant", "[native][yaml]")
{
    CHECK(rendered("!degrees 0x10") == "0.2792526803190927");
}

TEST_CASE("a tagged call of a global function converts", "[native][yaml]")
{
    CHECK(rendered("!radians radians(90)") == "1.5707963267948966");
}

TEST_CASE("a tagged member of the math namespace converts", "[native][yaml]")
{
    CHECK(rendered("!radians math.pi") == "3.141592653589793");
}

TEST_CASE("a tagged bare constant converts", "[native][yaml]")
{
    CHECK(rendered("!meters e") == "2.718281828459045");
}

TEST_CASE("a tagged integer power converts to a real", "[native][yaml]")
{
    CHECK(rendered("!meters 2**3") == "8.0");
}

TEST_CASE("a tagged boolean converts as a number", "[native][yaml]")
{
    CHECK(rendered("!radians True") == "1.0");
}

TEST_CASE("a tagged string literal converts by its spelling", "[native][yaml]")
{
    CHECK(rendered("!radians \"'1'\"") == "1.0");
}

TEST_CASE("a tagged integer with a digit separator converts", "[native][yaml]")
{
    CHECK(rendered("!radians 1_0") == "10.0");
}

TEST_CASE("a tagged text surrounded by spaces converts", "[native][yaml]")
{
    CHECK(rendered("!meters ' 2 '") == "2.0");
}

TEST_CASE("a tagged literal past the real range converts to infinity", "[native][yaml]")
{
    CHECK(rendered("!meters 1e400") == "inf");
}

TEST_CASE("a tagged infinity converts", "[native][yaml]")
{
    CHECK(rendered("!radians inf") == "inf");
}

TEST_CASE("a tagged not-a-number converts", "[native][yaml]")
{
    CHECK(rendered("!meters nan") == "nan");
}

TEST_CASE("a tagged read of a declared argument converts", "[native][yaml]")
{
    CHECK(rendered("!radians xacro.arg('x')") == "0.5");
}

TEST_CASE("a tagged name of a property refuses, since the operand scope holds no property", "[native][yaml]")
{
    const reading got = load("!radians q");
    refuses_once(got);
    CHECK(got.records.front().code == meios::diagnostic_code::undefined_property);
}

TEST_CASE("an empty tagged text refuses", "[native][yaml]")
{
    const reading got = load("!radians ''");
    refuses_once(got);
    CHECK(got.kind == meios::eval_failure_kind::error);
    CHECK(got.records.front().message.find("no expression") != std::string::npos);
}

TEST_CASE("a tagged read of an undeclared argument refuses", "[native][yaml]")
{
    const reading got = load("!radians xacro.arg('nope')");
    refuses_once(got);
    CHECK(got.records.front().message.find("nope") != std::string::npos);
}

TEST_CASE("a tagged text evaluating to a mapping refuses naming the kind", "[native][yaml]")
{
    const reading got = load("!radians dict(a=1)");
    refuses_once(got);
    CHECK(got.kind == meios::eval_failure_kind::error);
    CHECK(got.records.front().message.find("a mapping") != std::string::npos);
}

TEST_CASE("a tagged text evaluating to a string that spells no number refuses", "[native][yaml]")
{
    const reading got = load("!radians \"'abc'\"");
    refuses_once(got);
    CHECK(got.records.front().message.find("\"abc\"") != std::string::npos);
}

TEST_CASE("a tagged text loading a further document refuses as an error naming that no document loads there", "[native][yaml]")
{
    for(std::string_view tagged : {"!radians xacro.load_yaml('c.yaml')['r']", "!radians load_yaml('c.yaml')['r']"})
    {
        INFO(tagged);
        const reading got = load(std::string(tagged));
        refuses_once(got);
        CHECK(got.kind == meios::eval_failure_kind::error);
        CHECK(got.records.front().code == meios::diagnostic_code::expression_error);
        CHECK(got.records.front().message.find("no auxiliary document is loaded inside a unit-tagged value") != std::string::npos);
    }
}

TEST_CASE("a tagged text nested past the expression-depth ceiling refuses as exhausted", "[native][yaml]")
{
    const reading shallow = load("!radians " + std::string(10, '(') + '1' + std::string(10, ')'));
    const reading deep    = load("!radians " + std::string(20, '(') + '1' + std::string(20, ')'));

    CHECK(shallow.rendered == "1.0");
    refuses_once(deep);
    CHECK(deep.kind == meios::eval_failure_kind::exhausted);
}

TEST_CASE("a tagged evaluation is charged to the load's token counter", "[native][yaml]")
{
    const reading literal    = load("!radians 1.5");
    const reading expression = load("!radians pi/2");

    CHECK(literal.rendered == "1.5");
    CHECK(expression.tokens > literal.tokens);
}

#endif
