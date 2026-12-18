#include "native_yaml_probe.h"

#include <meios/xacro.h>

#include <meios/xacro/detail/timestamp.h>

#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <string>
#include <cstddef>
#include <string_view>

namespace
{

struct form
{
    std::string_view source;
    std::string_view str;
    std::string_view repr;
};

// Measured with PyYAML 6.0.3 under Python 3.14.9: str() of the loaded value, and its form inside a list.
constexpr form measured[] = {
    { "2020-01-02", "2020-01-02", "datetime.date(2020, 1, 2)" },
    { "2020-01-02T03:04:05Z", "2020-01-02 03:04:05+00:00", "datetime.datetime(2020, 1, 2, 3, 4, 5, tzinfo=datetime.timezone.utc)" },
    { "2020-01-02 03:04:05", "2020-01-02 03:04:05", "datetime.datetime(2020, 1, 2, 3, 4, 5)" },
    { "2020-01-02 00:00:00", "2020-01-02 00:00:00", "datetime.datetime(2020, 1, 2, 0, 0)" },
    { "2020-01-02 03:04:00", "2020-01-02 03:04:00", "datetime.datetime(2020, 1, 2, 3, 4)" },
    { "2020-01-02T03:04:05.5Z", "2020-01-02 03:04:05.500000+00:00", "datetime.datetime(2020, 1, 2, 3, 4, 5, 500000, tzinfo=datetime.timezone.utc)" },
    { "2020-01-02 03:04:05 -00:00", "2020-01-02 03:04:05+00:00", "datetime.datetime(2020, 1, 2, 3, 4, 5, tzinfo=datetime.timezone.utc)" },
    { "2020-01-02 03:04:05 +00:00", "2020-01-02 03:04:05+00:00", "datetime.datetime(2020, 1, 2, 3, 4, 5, tzinfo=datetime.timezone.utc)" },
    { "2020-01-02 03:04:05 Z", "2020-01-02 03:04:05+00:00", "datetime.datetime(2020, 1, 2, 3, 4, 5, tzinfo=datetime.timezone.utc)" },
    { "2020-01-02t03:04:05+02:00", "2020-01-02 03:04:05+02:00",
      "datetime.datetime(2020, 1, 2, 3, 4, 5, tzinfo=datetime.timezone(datetime.timedelta(seconds=7200)))" },
    { "2001-12-14 21:59:43.10 -5", "2001-12-14 21:59:43.100000-05:00",
      "datetime.datetime(2001, 12, 14, 21, 59, 43, 100000, tzinfo=datetime.timezone(datetime.timedelta(days=-1, seconds=68400)))" },
    { "2020-01-02 03:04:00-05:30", "2020-01-02 03:04:00-05:30",
      "datetime.datetime(2020, 1, 2, 3, 4, tzinfo=datetime.timezone(datetime.timedelta(days=-1, seconds=66600)))" },
    { "2001-12-14 21:59:43.123456789", "2001-12-14 21:59:43.123456", "datetime.datetime(2001, 12, 14, 21, 59, 43, 123456)" },
    { "2020-01-02 03:04:05.", "2020-01-02 03:04:05", "datetime.datetime(2020, 1, 2, 3, 4, 5)" },
    { "0001-01-01", "0001-01-01", "datetime.date(1, 1, 1)" },
    { "2020-02-29", "2020-02-29", "datetime.date(2020, 2, 29)" },
    { "2020-1-2 3:04:05", "2020-01-02 03:04:05", "datetime.datetime(2020, 1, 2, 3, 4, 5)" },
    { "2020-01-02T03:04:00.5", "2020-01-02 03:04:00.500000", "datetime.datetime(2020, 1, 2, 3, 4, 0, 500000)" },
    { "2020-01-02 03:04:05+5:75", "2020-01-02 03:04:05+06:15",
      "datetime.datetime(2020, 1, 2, 3, 4, 5, tzinfo=datetime.timezone(datetime.timedelta(seconds=22500)))" },
    { "2020-01-02 03:04:05-23:59", "2020-01-02 03:04:05-23:59",
      "datetime.datetime(2020, 1, 2, 3, 4, 5, tzinfo=datetime.timezone(datetime.timedelta(days=-1, seconds=60)))" },
    { "9999-12-31 23:59:59.999999", "9999-12-31 23:59:59.999999", "datetime.datetime(9999, 12, 31, 23, 59, 59, 999999)" },
};

}

TEST_CASE("the timestamp kind follows every earlier kind and grows no value", "[native][yaml][timestamp]")
{
    CHECK(static_cast<int>(meios::value_kind::null) == 0);
    CHECK(static_cast<int>(meios::value_kind::string) == 4);
    CHECK(static_cast<int>(meios::value_kind::mapping) == 6);
    CHECK(static_cast<int>(meios::value_kind::wide_integer) == 7);
    CHECK(static_cast<int>(meios::value_kind::timestamp) == 8);
    CHECK(sizeof(meios::detail::timestamp) <= sizeof(std::string));
    CHECK(meios::value{ meios::detail::timestamp{ 2020, 1, 2, false, 0, 0, 0, 0, false, 0 } }.kind() == meios::value_kind::timestamp);
}

#ifdef MEIOS_TEST_HAS_YAML

namespace
{

std::string rendered(std::string_view document, std::string_view reference)
{
    const native_yaml_test::run out = native_yaml_test::substitute(document, meios::evaluator_limits{}, meios::eval_policy::fail, reference);
    return out.survived ? out.text.substr(std::string_view("value ").size()) : "<refused>";
}

std::string expanded(std::string_view auxiliary, std::string_view body)
{
    meios::eval_scope scope;
    scope.install_text_loader(meios::text_resource_loader{ std::make_unique<native_yaml_test::fixed_loader>(std::string(auxiliary)) });
    scope.install_yaml_parser(meios::make_yaml_parser());
    const std::string document = "<?xml version=\"1.0\"?>\n<robot name=\"t\" xmlns:xacro=\"http://www.ros.org/wiki/xacro\">\n"
                                 "<xacro:property name=\"c\" value=\"${xacro.load_yaml('aux.yaml')}\"/>\n" + std::string(body) + "\n</robot>\n";
    meios::source_stack sources;
    meios::log_sink silent;
    const meios::expected<meios::expansion, meios::expansion_error> out =
        meios::expand(document, scope, sources, "stamp.urdf.xacro", meios::expansion_limits{}, silent);
    return out ? out->document : std::string("<refused>");
}

}

TEST_CASE("a date and a datetime read into a property render as Python writes them", "[native][yaml][timestamp]")
{
    const std::string out = expanded("d: 2020-01-02\ndt: 2020-01-02T03:04:05Z\n", "<a d=\"${c['d']}\" dt=\"${c['dt']}\"/>");

    CHECK(out.find("d=\"2020-01-02\" dt=\"2020-01-02 03:04:05+00:00\"") != std::string::npos);
}

TEST_CASE("every measured timestamp renders its str form at the top level", "[native][yaml][timestamp]")
{
    for(const form &row : measured)
    {
        INFO("source [" << row.source << ']');
        CHECK(rendered("a: " + std::string(row.source) + '\n', "${xacro.load_yaml(params_file)['a']}") == row.str);
    }
}

TEST_CASE("a timestamp inside a list is written in its repr form and read back as at the top level", "[native][yaml][timestamp]")
{
    for(const form &row : measured)
    {
        INFO("source [" << row.source << ']');
        const std::string document = "l:\n  - " + std::string(row.source) + '\n';
        CHECK(rendered(document, "${xacro.load_yaml(params_file)['l']}") == '[' + std::string(row.repr) + ']');
        CHECK(rendered(document, "${xacro.load_yaml(params_file)['l'][0]}") == row.str);
    }
}

TEST_CASE("a timestamp held by a mapping inside a container is written in its repr form", "[native][yaml][timestamp]")
{
    const std::string_view document = "a:\n  k: 2020-01-02\nb:\n  - k: 2020-01-02 03:04:05\n";

    CHECK(rendered(document, "${xacro.load_yaml(params_file)['a']}") == "{'k': datetime.date(2020, 1, 2)}");
    CHECK(rendered(document, "${xacro.load_yaml(params_file)['b']}") == "[{'k': datetime.datetime(2020, 1, 2, 3, 4, 5)}]");
    CHECK(rendered(document, "${xacro.load_yaml(params_file)['a']['k']}") == "2020-01-02");
}

TEST_CASE("a timestamp is true in a condition", "[native][yaml][timestamp]")
{
    CHECK(rendered("a: 2020-01-02\n", "${'yes' if xacro.load_yaml(params_file)['a'] else 'no'}") == "yes");
    CHECK(rendered("a: 2020-01-02 00:00:00\n", "${not xacro.load_yaml(params_file)['a']}") == "False");
    const std::string out = expanded("d: 2020-01-02\n", "<xacro:if value=\"${c['d']}\"><taken/></xacro:if><xacro:unless value=\"${c['d']}\"><skipped/></xacro:unless>");
    CHECK(out.find("<taken") != std::string::npos);
    CHECK(out.find("<skipped") == std::string::npos);
}

#endif
