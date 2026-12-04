#include "wide_text.h"
#include "document_probe.h"
#include "native_yaml_character.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <cstdint>
#include <string_view>

#ifdef MEIOS_TEST_HAS_YAML

namespace
{

using namespace wide_text;
using namespace yaml_character;

bool refuses_alike(std::u32string_view text, std::uint32_t point, std::string_view where)
{
    const std::string spelling = spelled_in_utf8(text);
    if(!refuses_naming(spelling, point, where))
        return false;
    const document_probe::outcome spelled = document_probe::read(spelling);
    for(const encoding &as : {utf16le, utf16be, utf32le, utf32be})
    {
        const document_probe::outcome out = document_probe::read(encoded(text, as));
        UNSCOPED_INFO("width " << as.width << ", little " << as.little << ", messages " << out.messages.size());
        if(out.parsed.has_value() || out.failure != meios::yaml_failure::refused || out.messages != spelled.messages)
            return false;
    }
    return true;
}

}

TEST_CASE("a C0 control character refuses as a document that does not parse, with the same message in every encoding", "[native][yaml]")
{
    CHECK(refuses_naming("k: a\x04z\n", 0x04u, "1, column 5"));
    const document_probe::outcome spelled = document_probe::read("k: a\x04z\n");
    for(const encoding &as : {utf16le, utf16be, utf32le, utf32be})
    {
        INFO("width " << as.width << ", little " << as.little);
        const document_probe::outcome out = document_probe::read(encoded(U"k: a\x04z\n", as));
        CHECK_FALSE(out.parsed.has_value());
        CHECK(out.failure == meios::yaml_failure::refused);
        CHECK(out.messages == spelled.messages);
    }
    for(std::uint32_t point = 0; point < 0x20u; ++point)
    {
        if(point == 0x09u || point == 0x0Au || point == 0x0Du)
            continue;
        std::string document = "k: a";
        document += static_cast<char>(point);
        CHECK(refuses_naming(document + "z\n", point, "1, column 5"));
    }
    CHECK(refuses_naming("k: v # a\x01\n", 0x01u, "1, column 9"));
    CHECK(refuses_naming("a\x02z: v\n", 0x02u, "1, column 2"));
    CHECK(refuses_naming("\x1Fk: v\n", 0x1Fu, "1, column 1"));
    CHECK(refuses_naming("k: caf\xC3\xA9\nm: \x07\n", 0x07u, "2, column 4"));
    const std::string after_mark = std::string("\xEF\xBB\xBF") + std::string("a\0: 1\n", 6);
    CHECK(refuses_naming(after_mark, 0x00u, "1, column 2"));
    const document_probe::outcome escaped = document_probe::read("k: \"a\\x04z\"\n");
    REQUIRE(escaped.parsed.has_value());
    CHECK(escaped.parsed->at("k")->text() == "a\x04z");
}

TEST_CASE("tab, line feed and carriage return read in every encoding", "[native][yaml]")
{
    const document_probe::outcome tab = document_probe::read("k: a\tb\n");
    REQUIRE(tab.parsed.has_value());
    CHECK(tab.parsed->at("k")->text() == "a\tb");
    const document_probe::outcome lines = document_probe::read("k: v\r\nm: w\r\n");
    REQUIRE(lines.parsed.has_value());
    CHECK(document_probe::entries_of(*lines.parsed) == "k=v,m=w");
    for(const encoding &as : {utf16le, utf16be, utf32le, utf32be})
    {
        INFO("width " << as.width << ", little " << as.little);
        CHECK(reads_alike(U"k: a\tb\n", "k: a\tb\n", as));
        CHECK(reads_alike(U"k: v\r\nm: w\r\n", "k: v\r\nm: w\r\n", as));
        CHECK(reads_alike(U"k: \"a b\"\n", "k: \"a b\"\n", as));
    }
}

TEST_CASE("an unmarked document whose second character is not narrow is read as UTF-8, so a zero byte in it refuses, while genuine unmarked UTF-16 and UTF-32 documents read",
          "[native][yaml]")
{
    CHECK(refuses_naming(std::string("a\0: 1\n", 6), 0x00u, "1, column 2"));
    CHECK(refuses_naming(std::string("a\0: 1", 5), 0x00u, "1, column 2"));
    CHECK(refuses_naming(std::string("\0a: 1\n", 6), 0x00u, "1, column 1"));
    for(const encoding &as : {utf16le_unmarked, utf16be_unmarked, utf32le_unmarked, utf32be_unmarked})
    {
        INFO("width " << as.width << ", little " << as.little);
        CHECK(reads_alike(U"k: v\nn: é\n", "k: v\nn: \xC3\xA9\n", as));
        CHECK(reads_alike(U"ab: [1, 2]\n", "ab: [1, 2]\n", as));
    }
}

TEST_CASE("DEL, a C1 control other than next line, U+FFFE and U+FFFF refuse as a document that does not parse, with the same message in every encoding", "[native][yaml]")
{
    for(const std::uint32_t point : {0x7Fu, 0x80u, 0x84u, 0x86u, 0x9Fu, 0xFFFEu, 0xFFFFu})
    {
        INFO("point " << code_of(point));
        CHECK(refuses_alike(holding(U"k: a", point, U"z\n"), point, "1, column 5"));
        CHECK(refuses_alike(holding(U"k: v # a", point, U"\n"), point, "1, column 9"));
        CHECK(refuses_alike(holding(U"a", point, U"z: v\n"), point, "1, column 2"));
    }
    CHECK(holds(message_of("k: a\x7Fz\n"), "it holds the control character U+007F at"));
    CHECK(holds(message_of("k: a\xC2\x9Fz\n"), "it holds the control character U+009F at"));
    CHECK(holds(message_of("k: a\xEF\xBF\xBEz\n"), "it holds the noncharacter U+FFFE at"));
    CHECK(holds(message_of("k: a\xEF\xBF\xBFz\n"), "it holds the noncharacter U+FFFF at"));
}

#endif
