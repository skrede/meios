#include <meios/io/manifest_name.h>

#include <meios/expected.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <string_view>

using meios::detail::manifest_name;
using meios::detail::manifest_fault;

namespace
{

std::string named(std::string_view name)
{
    return "<package format=\"2\"><name>" + std::string(name) + "</name></package>";
}

void check_name(const std::string &bytes, std::string_view name)
{
    INFO("manifest: " << Catch::Detail::stringify(bytes));
    const meios::expected<std::string, manifest_fault> read = manifest_name(bytes);
    REQUIRE(read.has_value());
    CHECK(*read == name);
}

void check_fault(const std::string &bytes, manifest_fault fault)
{
    INFO("manifest: " << Catch::Detail::stringify(bytes));
    const meios::expected<std::string, manifest_fault> read = manifest_name(bytes);
    REQUIRE_FALSE(read.has_value());
    CHECK((read.error() == fault));
}

std::string utf16(std::string_view ascii, bool big_endian)
{
    std::string wide = big_endian ? "\xFE\xFF" : "\xFF\xFE";
    for(const char c : ascii)
        wide += big_endian ? std::string{'\0', c} : std::string{c, '\0'};
    return wide;
}

}

TEST_CASE("a manifest's name is read without the white space around it", "[io][manifest_name]")
{
    check_name(named("arm"), "arm");
    check_name(named(" \t\r\n arm \n"), "arm");
    check_name(named("my arm"), "my arm");
    check_name("<?xml version=\"1.0\"?>\n<!-- a comment --><package><version>1</version><name>arm</name><name>other</name></package>", "arm");
}

TEST_CASE("a manifest's name is read whatever its encoding, and with its entities resolved", "[io][manifest_name]")
{
    check_name("\xEF\xBB\xBF" + named("arm"), "arm");
    check_name(utf16(named("arm"), false), "arm");
    check_name(utf16(named("arm"), true), "arm");
    check_name(named("a&#x72;m&amp;"), "arm&");
    check_name(named("<![CDATA[arm]]>"), "arm");
}

TEST_CASE("a manifest that names nothing and one that does not parse are told apart", "[io][manifest_name]")
{
    check_fault("<package/>", manifest_fault::nameless);
    check_fault(named(""), manifest_fault::nameless);
    check_fault(named(" \n "), manifest_fault::nameless);
    check_fault("<package><export><name>arm</name></export></package>", manifest_fault::nameless);
    check_fault("", manifest_fault::unparsed);
    check_fault("arm", manifest_fault::unparsed);
    check_fault("<package><name>arm</name>", manifest_fault::unparsed);
}
