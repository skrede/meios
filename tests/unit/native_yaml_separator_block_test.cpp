#include "wide_text.h"
#include "document_probe.h"
#include "native_yaml_character.h"

#include <catch2/catch_test_macros.hpp>

#include <span>
#include <string>
#include <cstdint>
#include <utility>
#include <optional>
#include <algorithm>
#include <string_view>

#ifdef MEIOS_TEST_HAS_YAML

namespace
{

using namespace wide_text;
using namespace yaml_character;

using reading = std::pair<std::u32string_view, std::u32string_view>;

constexpr std::uint32_t separators[] = {0x2028u, 0x2029u};

std::u32string with(std::u32string text, std::uint32_t one)
{
    std::replace(text.begin(), text.end(), U'~', static_cast<char32_t>(one));
    return text;
}

std::optional<std::string> k_read(std::string_view document)
{
    const document_probe::outcome out   = document_probe::read(document);
    const std::optional<meios::value> k = out.parsed ? out.parsed->at("k") : std::nullopt;
    return k ? k->text() : std::nullopt;
}

bool loads_k_as(std::u32string_view text, std::u32string_view held)
{
    bool alike = k_read(spelled_in_utf8(text)) == spelled_in_utf8(held);
    for(const encoding &as : {utf16le, utf16be, utf32le, utf32be})
    {
        UNSCOPED_INFO("width " << as.width << ", little " << as.little);
        alike = reads_alike(text, spelled_in_utf8(text), as) && alike;
    }
    return alike;
}

bool reads_everywhere(std::u32string_view text, std::string_view spelling)
{
    const document_probe::outcome spelled = document_probe::read(spelling);
    const document_probe::outcome out     = document_probe::read(spelled_in_utf8(text));
    bool alike                            = spelled.parsed.has_value() && out.parsed.has_value() && *out.parsed == *spelled.parsed;
    for(const encoding &as : {utf16le, utf16be, utf32le, utf32be})
    {
        UNSCOPED_INFO("width " << as.width << ", little " << as.little);
        alike = reads_alike(text, spelling, as) && alike;
    }
    return alike;
}

void check_readings(std::span<const reading> readings)
{
    for(const std::uint32_t one : separators)
        for(const auto &[document, held] : readings)
        {
            INFO(code_of(one) << " in [" << spelled_in_utf8(document) << "]");
            CHECK(loads_k_as(with(std::u32string(document), one), with(std::u32string(held), one)));
        }
}

}

TEST_CASE("a literal block scalar keeps a line or paragraph separator as the break it is", "[native][yaml]")
{
    const reading literals[] = {
            {U"k: |\n  a~  b\n", U"a~b\n"},           {U"k: |~  a~  b~", U"a~b~"},          {U"k: |\n  a ~  b\n", U"a ~b\n"},  {U"k: |\n  a\n~  b\n", U"a\n~b\n"},
            {U"k: |\n  a\r\n  b~  c\n", U"a\nb~c\n"}, {U"k: |\n\n~  a~  b\n", U"\n~a~b\n"}, {U"k: &x |\n  a~  b\n", U"a~b\n"}, {U"k: |\n  a~  \n  b\n", U"a~\nb\n"},
    };
    check_readings(literals);
}

TEST_CASE("a folded block scalar never folds a line or paragraph separator into a space", "[native][yaml]")
{
    const reading folds[] = {
            {U"k: >\n  a~  b\n", U"a~b\n"},       {U"k: >\n  a~  b\n  c\n", U"a~b c\n"},      {U"k: >\n  a~\n  b\n", U"a~\nb\n"},     {U"k: >\n  a\n  b~\n  c\n", U"a b~\nc\n"},
            {U"k: >\n  a\n~  b\n", U"a~b\n"},     {U"k: >\n  a\n    b~  c\n", U"a\n  b~c\n"}, {U"k: >\n  a~\n\n  b\n", U"a~\n\nb\n"}, {U"k: >\n  a~~  b\n", U"a~~b\n"},
            {U"k: >\n  a\n~\n  b\n", U"a~\nb\n"}, {U"k: >\n  a\n\n~  b\n", U"a\n~b\n"},       {U"k: >\n  a\r~  b\n", U"a~b\n"},       {U"k: >\n  a~    b\n  c\n", U"a~  b\nc\n"},
            {U"k: >\n  a~  \n  b\n", U"a~\nb\n"}, {U"k: &x >\n  a~  b\n", U"a~b\n"},          {U"k: > # c~  a~  b~", U"a~b~"},        {U"k: >\n  a~  b", U"a~b"},
    };
    check_readings(folds);
}

TEST_CASE("chomping and the indentation indicator keep a separator as the final break", "[native][yaml]")
{
    const reading tails[] = {
            {U"k: |-~  a~", U"a"},    {U"k: |+~  a~~", U"a~~"},          {U"k: >-~  a~  b~", U"a~b"},   {U"k: >+~  a~~", U"a~~"}, {U"k: >+\n  a~\n~", U"a~\n~"},
            {U"k: |2~   a~", U" a~"}, {U"k: >2\n   a~  b\n", U" a~b\n"}, {U"k: >\n  a\n  b~", U"a b~"}, {U"k: >\n  a~  ", U"a~"}, {U"k: |+\n ~j: 1", U"~"},
            {U"k: |\n ~j: 1", U""},   {U"k: >+\n  ~  ~", U"~~"},         {U"k: |+\n  a~~", U"a~~"},
    };
    check_readings(tails);
    CHECK(reads_everywhere(holding(U"k: |\n  a", 0x2028u, U"b: 2"), "k: \"a\\L\"\nb: 2"));
    CHECK(reads_everywhere(holding(U"k: |\n  a", 0x2029u, U"b: 2"), "k: \"a\\P\"\nb: 2"));
    CHECK(reads_everywhere(holding(U"- >\n  a", 0x2028u, U"  b\n- c\n"), "[\"a\\Lb\\n\", c]"));
}

TEST_CASE("a block scalar without a separator reads as before", "[native][yaml]")
{
    CHECK(loads_k_as(U"k: >\n  a\n  b\n", U"a b\n"));
    CHECK(loads_k_as(U"k: |-\n  a\n", U"a"));
    CHECK(reads_everywhere(holding(U"k: >\n  a\n  b\nj: x", 0x2028u, U" y"), "k: \"a b\\n\"\nj: \"x\\Ly\""));
}

#endif
