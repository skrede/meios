#include "native_yaml_probe.h"

#include <meios/xacro.h>

#include <catch2/catch_test_macros.hpp>

#ifdef MEIOS_TEST_HAS_YAML
    #include <meios/yaml/parser.h>
#endif

#include <string>
#include <cstdint>
#include <utility>
#include <optional>
#include <string_view>
#include <initializer_list>

#ifdef MEIOS_TEST_HAS_YAML

using namespace native_yaml_test;

namespace
{

struct yaml_case
{
    std::string_view document;
    std::string_view reference;
    std::string_view rendered;
};

void require_renders(std::initializer_list<yaml_case> rows)
{
    const meios::evaluator_limits ceilings;
    for(const yaml_case &row : rows)
    {
        INFO("document [" << row.document << "] reference " << row.reference);
        const run out = substitute(row.document, ceilings, meios::eval_policy::fail, row.reference);
        REQUIRE(out.survived);
        CHECK(out.text == "value " + std::string(row.rendered));
    }
}

constexpr std::string_view read_r = "${xacro.load_yaml(params_file)['r']}";

}

TEST_CASE("an auxiliary document's infinity and NaN spellings read as reals", "[native][yaml]")
{
    require_renders({{"r: .inf\n", read_r, "inf"},
                     {"r: +.inf\n", read_r, "inf"},
                     {"r: -.inf\n", read_r, "-inf"},
                     {"r: .nan\n", read_r, "nan"},
                     {"r: .NaN\n", read_r, "nan"},
                     {"r: .inf\n", "${xacro.load_yaml(params_file)['r'] > 1e308}", "True"}});
}

TEST_CASE("an auxiliary document's integer outside 64 bits reads as that integer", "[native][yaml]")
{
    require_renders({{"r: 99999999999999999999\n", read_r, "99999999999999999999"},
                     {"r: -99999999999999999999\n", "${xacro.load_yaml(params_file)['r'] + 1}", "-99999999999999999998"},
                     {"r: 0x1ffffffffffffffffff\n", read_r, "9444732965739290427391"},
                     {"r: 1_0000_0000_0000_0000_0000\n", read_r, "100000000000000000000"}});
}

TEST_CASE("an auxiliary document's real past the double range reads as an infinity or a zero of its sign", "[native][yaml]")
{
    require_renders({{"r: 1.0e+400\n", read_r, "inf"},
                     {"r: -1.0e+400\n", read_r, "-inf"},
                     {"r: +1.0e+400\n", read_r, "inf"},
                     {"r: 1.0E+400\n", read_r, "inf"},
                     {"r: .5e+400\n", read_r, "inf"},
                     {"r: 1_0.0e+400\n", read_r, "inf"},
                     {"r: 1.0e-400\n", read_r, "0.0"},
                     {"r: -1.0e-400\n", read_r, "-0.0"},
                     {"r: 0.0e+400\n", read_r, "0.0"},
                     {"r: 1.0e+400\n", "${xacro.load_yaml(params_file)['r'] > 1e308}", "True"}});
}

TEST_CASE("a real spelled without a point or an exponent sign stays text", "[native][yaml]")
{
    require_renders({{"r: 1e400\n", read_r, "1e400"}, {"r: 1.0e400\n", read_r, "1.0e400"}});
}

TEST_CASE("an integer past the digit ceiling is refused rather than truncated", "[native][yaml]")
{
    const probe got = read("r: " + std::string(4301, '9') + "\n");
    CHECK_FALSE(got.parsed.has_value());
    CHECK(got.failure == meios::yaml_failure::unsupported);
}

TEST_CASE("every NaN key of a mapping is one key, holding the last value", "[native][yaml]")
{
    const probe got = read(".nan: 1\n.nan: 2\n1.0: 3\n");
    REQUIRE(got.parsed.has_value());
    CHECK(got.parsed->size() == 2);
    CHECK(got.parsed->at(0) == meios::value{ std::int64_t{ 2 } }.with_yaml_origin());
    CHECK(got.parsed->at(meios::detail::scalar_key{ 1.0 }) == meios::value{ std::int64_t{ 3 } }.with_yaml_origin());
}

TEST_CASE("an integer outside 64 bits as a mapping key is refused", "[native][yaml]")
{
    const probe got = read("99999999999999999999: a\n");
    CHECK_FALSE(got.parsed.has_value());
    CHECK(got.failure == meios::yaml_failure::unsupported);
}

#endif
