#include "wide_text.h"
#include "document_probe.h"
#include "native_yaml_character.h"

#include <catch2/catch_test_macros.hpp>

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

constexpr std::uint32_t separators[] = {0x2028u, 0x2029u};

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

bool refused(std::string_view document)
{
    const document_probe::outcome out = document_probe::read(document);
    return !out.parsed && out.failure == meios::yaml_failure::refused && out.messages.size() == 1 && holds(out.messages.front(), "does not parse");
}

bool refused_everywhere(std::u32string_view text)
{
    bool refusing = refused(spelled_in_utf8(text));
    for(const encoding &as : {utf16le, utf16be, utf32le, utf32be})
        refusing = refused(encoded(text, as)) && refusing;
    return refusing;
}

}

TEST_CASE("line and paragraph separators read as line breaks wherever a line feed reads, in every encoding", "[native][yaml]")
{
    for(const std::uint32_t one : separators)
    {
        INFO(code_of(one));
        CHECK(reads_everywhere(holding(U"a: 1", one, U"b: 2"), "a: 1\nb: 2"));
        CHECK(reads_everywhere(holding(U"k: a", one, U"b: 2"), "k: a\nb: 2"));
        CHECK(reads_everywhere(holding(U"k: a # c", one, U"b: 2"), "k: a\nb: 2"));
        CHECK(reads_everywhere(holding(U"# c", one, U"k: v"), "k: v"));
        CHECK(reads_everywhere(holding(U"k: a\r", one, U"b: 2"), "k: a\nb: 2"));
        CHECK(reads_everywhere(holding(U"k: a\r\r", one, U"b: 2"), "k: a\nb: 2"));
        CHECK(reads_everywhere(holding(U"- a", one, U"- b"), "[a, b]"));
        CHECK(reads_everywhere(holding(U"k: [a,", one, U"b]"), "k: [a, b]"));
        CHECK(reads_everywhere(holding(U"a: 1\n", one, U"\nb: 2"), "a: 1\nb: 2"));
        CHECK(reads_everywhere(holding(U"k: &x a", one, U"j: *x"), "k: a\nj: a"));
        CHECK(reads_everywhere(holding(U"k: a", one, U""), "k: a"));
        CHECK(reads_everywhere(holding(holding(U"k:", one, U"  - a"), one, U"  - b"), "k: [a, b]"));
        CHECK(reads_everywhere(holding(U"k:", one, U"  j: v"), "k: {j: v}"));
        const document_probe::outcome two = document_probe::read(spelled_in_utf8(holding(U"a: 1", one, U"b: 2")));
        REQUIRE(two.parsed.has_value());
        CHECK(document_probe::entries_of(*two.parsed) == "a=1,b=2");
        CHECK(reads_everywhere(holding(U"k: a", one, U"b"), "k: a\nb"));
        CHECK(refused("[a, b\n, c]"));
        CHECK(refused_everywhere(holding(U"[a, b", one, U", c]")));
        CHECK(refused_everywhere(holding(U"a", one, U": v")));
        CHECK(refuses_naming(spelled_in_utf8(holding(U"a: 1", one, U"k: a\x04z\n")), 0x04u, "2, column 5"));
    }
}

TEST_CASE("a flow scalar crossing a line or paragraph separator keeps the separator where a line feed would fold to a space", "[native][yaml]")
{
    const std::pair<std::u32string_view, std::u32string_view> folds[] = {
            {U"k: a~ z", U"a~z"},
            {U"k: a  ~ z", U"a~z"},
            {U"k: a~~ z", U"a~~z"},
            {U"k: a\n~ z", U"a~z"},
            {U"k: a~\n z", U"a~\nz"},
            {U"k: a\n\n~ z", U"a\n~z"},
            {U"k: a\r~ z", U"a~z"},
            {U"k: a~  z~ y", U"a~z~y"},
            {U"k: \x00E9~ \x00E8", U"\x00E9~\x00E8"},
            {U"k: &x a~ z", U"a~z"},
            {U"k: &x~  a~  z", U"a~z"},
            {U"k: \"a~   z\"", U"a~z"},
            {U"k: \"a  ~z\"", U"a~z"},
            {U"k: \"a\\~  z\"", U"az"},
            {U"k: \"a\\~~z\"", U"a~z"},
            {U"k: \"a\\\n~z\"", U"a~z"},
            {U"k: \"a\n~z\"", U"a~z"},
            {U"k: \"a~\nz\"", U"a~\nz"},
            {U"k: \"a\r~z\"", U"a~z"},
            {U"k: \"~z\"", U"~z"},
            {U"k: \"a~\"", U"a~"},
            {U"k: \"a ~ \"", U"a~"},
            {U"k: \"a\\tb~c\\x41\"", U"a\tb~cA"},
            {U"k: \"a\\\\~z\"", U"a\\~z"},
            {U"k: \"a\\_~ z\"", U"a\x00A0~z"},
            {U"k: \"a\\N~z\"", U"a\u0085~z"},
            {U"k: \"\\u00e9~z\\u20AC\"", U"\x00E9~z\x20AC"},
            {U"k: &x \"a~z\"", U"a~z"},
            {U"k: 'a''~b'", U"a'~b"},
            {U"k: 'a~  z'", U"a~z"},
            {U"k: 'a~~z'", U"a~~z"},
            {U"k: '~z'", U"~z"},
            {U"{k: a~ z}", U"a~z"},
    };
    for(const std::uint32_t one : separators)
        for(const auto &[document, held] : folds)
        {
            INFO(code_of(one) << " in [" << spelled_in_utf8(document) << "]");
            CHECK(loads_k_as(with(std::u32string(document), one), with(std::u32string(held), one)));
        }
    CHECK(k_read("k: \"\\U0001F600\xE2\x80\xA8z\"") == "\xF0\x9F\x98\x80\xE2\x80\xA8z");
}

TEST_CASE("the separator escapes and next line read as before", "[native][yaml]")
{
    CHECK(loads_k_as(U"k: \"a\\Lz\"", U"a\x2028z"));
    CHECK(loads_k_as(U"k: \"a\\Pz\"", U"a\x2029z"));
    CHECK(loads_k_as(holding(U"k: \"a", 0x85u, U"z\""), U"a z"));
    CHECK(loads_k_as(holding(U"k: a", 0x85u, U" z"), U"a z"));
    CHECK(loads_k_as(U"k: \"a\\N z\"", U"a\u0085 z"));
}

#endif
