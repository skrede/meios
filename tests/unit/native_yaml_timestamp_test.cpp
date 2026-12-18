#include "native_yaml_probe.h"

#include <meios/xacro.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <string_view>

#ifdef MEIOS_TEST_HAS_YAML

namespace
{

bool names(const native_yaml_test::probe &read, std::string_view fragment)
{
    return read.messages.size() == 1 && read.messages.front().find(fragment) != std::string::npos;
}

meios::value_kind kind_of(std::string_view scalar)
{
    const native_yaml_test::probe read = native_yaml_test::read("a: " + std::string(scalar) + '\n');
    REQUIRE(read.parsed.has_value());
    return read.parsed->at("a")->kind();
}

}

TEST_CASE("a timestamp-shaped scalar whose calendar does not exist refuses the load", "[native][yaml][timestamp]")
{
    const std::string_view absent[] = { "2020-13-45",          "2020-02-30",          "2019-02-29",
                                        "2020-01-02 25:00:00", "2020-01-02 03:60:00", "2020-01-02 03:04:60",
                                        "2020-01-02 03:04:05+24:00", "2020-01-02 03:04:05-24:00", "0000-01-01" };
    for(std::string_view scalar : absent)
    {
        INFO("scalar [" << scalar << ']');
        const native_yaml_test::probe read = native_yaml_test::read("l:\n  - " + std::string(scalar) + '\n');
        CHECK_FALSE(read.parsed.has_value());
        CHECK(read.failure == meios::yaml_failure::refused);
        CHECK(names(read, "a date or time that does not exist, '" + std::string(scalar) + '\''));
    }
}

TEST_CASE("the first and last days the calendar admits load as timestamps", "[native][yaml][timestamp]")
{
    CHECK(kind_of("2020-02-29") == meios::value_kind::timestamp);
    CHECK(kind_of("0001-01-01") == meios::value_kind::timestamp);
    CHECK(kind_of("9999-12-31 23:59:59") == meios::value_kind::timestamp);
    CHECK(kind_of("2020-01-02 03:04:05-23:59") == meios::value_kind::timestamp);
}

TEST_CASE("a scalar outside the timestamp shape stays text", "[native][yaml][timestamp]")
{
    const std::string_view texts[] = { "2020-1-2",  "2020-01-02x", "20200-01-02", "2020-01-02T03:04",
                                       "2020-01-02T03:04:05z", "2020-01-02T03:04:05+123", "2020-01-02T03:04:05+02:0" };
    for(std::string_view scalar : texts)
    {
        INFO("scalar [" << scalar << ']');
        const native_yaml_test::probe read = native_yaml_test::read("a: " + std::string(scalar) + '\n');
        REQUIRE(read.parsed.has_value());
        CHECK(read.parsed->at("a")->text() == std::string(scalar));
    }
}

TEST_CASE("a quoted or str-tagged date stays text", "[native][yaml][timestamp]")
{
    const std::string_view spellings[] = { "'2020-01-02'", "\"2020-01-02\"", "!!str 2020-01-02", "!!str 2020-13-45" };
    for(std::string_view spelling : spellings)
    {
        INFO("spelling [" << spelling << ']');
        const native_yaml_test::probe read = native_yaml_test::read("a: " + std::string(spelling) + '\n');
        REQUIRE(read.parsed.has_value());
        CHECK(read.parsed->at("a")->kind() == meios::value_kind::string);
        CHECK_FALSE(read.counters.constructs.holds(meios::evaluator_construct::unit_tag));
    }
}

TEST_CASE("a date or a datetime as a mapping key refuses as unsupported", "[native][yaml][timestamp]")
{
    const std::string_view documents[] = { "2020-01-02: x\n", "2020-01-02 03:04:05: x\n", "a: &d 2020-01-02\nb: {*d : x}\n" };
    for(std::string_view document : documents)
    {
        INFO("document [" << document << ']');
        const native_yaml_test::probe read = native_yaml_test::read(document);
        CHECK_FALSE(read.parsed.has_value());
        CHECK(read.failure == meios::yaml_failure::unsupported);
        CHECK(names(read, "a date or time as a mapping key"));
    }
}

#endif
