#include "wide_text.h"
#include "document_probe.h"
#include "native_yaml_character.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <utility>
#include <cstdint>
#include <string_view>

#ifdef MEIOS_TEST_HAS_YAML

namespace
{

using namespace wide_text;
using namespace yaml_character;

constexpr std::uint32_t next_line = 0x85u;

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

}

TEST_CASE("next line reads as a line break wherever a line feed reads, in every encoding", "[native][yaml]")
{
    CHECK(reads_everywhere(holding(U"k: a", next_line, U""), "k: a"));
    CHECK(reads_everywhere(holding(U"k: a", next_line, U""), "k: a\n"));
    CHECK(reads_everywhere(holding(U"a: 1", next_line, U"b: 2"), "a: 1\nb: 2"));
    const document_probe::outcome two = document_probe::read(spelled_in_utf8(holding(U"a: 1", next_line, U"b: 2")));
    REQUIRE(two.parsed.has_value());
    CHECK(document_probe::entries_of(*two.parsed) == "a=1,b=2");
    CHECK(reads_everywhere(holding(U"k: \"a", next_line, U"z\"\n"), "k: a z\n"));
    CHECK(reads_everywhere(holding(U"# c", next_line, U"k: v\n"), "k: v\n"));
    CHECK(reads_everywhere(holding(U"[a,", next_line, U"b]\n"), "[a, b]\n"));
    CHECK(reads_everywhere(holding(U"k: a", next_line, U" z\n"), "k: a z\n"));
    CHECK(reads_everywhere(holding(holding(U"k: |", next_line, U"  a"), next_line, U""), "k: \"a\\n\"\n"));
    CHECK(reads_everywhere(holding(U"k: \"a\r", next_line, U"z\"\n"), "k: \"a\\nz\"\n"));
    CHECK(reads_everywhere(holding(U"k: |\n  a\r", next_line, U"  b\n"), "k: \"a\\n\\nb\\n\"\n"));
    CHECK(reads_everywhere(holding(U"k: \"a\r\r", next_line, U"z\"\n"), "k: \"a\\n\\nz\"\n"));
    CHECK(reads_everywhere(holding(U"k: |\n  a\r\r", next_line, U"  b\n"), "k: \"a\\n\\n\\nb\\n\"\n"));
    CHECK(reads_everywhere(holding(U"k: \"a\r", next_line, U"\nz\"\n"), "k: \"a\\n\\nz\"\n"));
    CHECK(reads_everywhere(holding(U"k: a", next_line, U"z\n"), "k: a\nz\n"));
}

TEST_CASE("the next line escapes write the character itself, as the no-break space escape does, and a refused character after a raw next line is named on the next line",
          "[native][yaml]")
{
    const std::pair<std::string_view, std::string_view> escapes[] = {
            {"k: \"a\\Nz\"\n", "a\xC2\x85z"},   {"k: \"a\\x85z\"\n", "a\xC2\x85z"},           {"k: \"a\\_z\"\n", "a\xC2\xA0z"},
            {"k: \"a\\xA0z\"\n", "a\xC2\xA0z"}, {"k: \"\xC3\xA9\\N\"\n", "\xC3\xA9\xC2\x85"}, {"k: \"\\N\\_\xC3\xA9\"\n", "\xC2\x85\xC2\xA0\xC3\xA9"}};
    for(const auto &[escaped, held] : escapes)
    {
        INFO("document [" << escaped << "]");
        const document_probe::outcome out = document_probe::read(escaped);
        REQUIRE(out.parsed.has_value());
        CHECK(out.parsed->at("k")->text() == held);
    }
    const document_probe::outcome keyed = document_probe::read("\"a\\Nz\": v\n");
    REQUIRE(keyed.parsed.has_value());
    CHECK(document_probe::entries_of(*keyed.parsed) == "a\xC2\x85z=v");
    CHECK(refuses_naming(spelled_in_utf8(holding(U"a: 1", next_line, U"k: a\x04z\n")), 0x04u, "2, column 5"));
}

#endif
