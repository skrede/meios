#include "document_probe.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <string_view>
#include <initializer_list>

#ifdef MEIOS_TEST_HAS_YAML

namespace
{

struct encoding
{
    std::size_t width;
    bool little;
    bool marked;
};

constexpr encoding utf16le{2, true, true};
constexpr encoding utf16be{2, false, true};
constexpr encoding utf32le{4, true, true};
constexpr encoding utf32be{4, false, true};
constexpr encoding utf16le_unmarked{2, true, false};
constexpr encoding utf16be_unmarked{2, false, false};
constexpr encoding utf32le_unmarked{4, true, false};
constexpr encoding utf32be_unmarked{4, false, false};

void put(std::string &out, std::uint32_t unit, const encoding &as)
{
    for(std::size_t at = 0; at < as.width; ++at)
    {
        const std::size_t shift = 8 * (as.little ? at : as.width - 1 - at);
        out += static_cast<char>((unit >> shift) & 0xFFu);
    }
}

// A code point past the basic plane is spelled in UTF-16 as a surrogate pair (RFC 2781).
std::string encoded(std::u32string_view text, const encoding &as)
{
    std::string out;
    if(as.marked)
        put(out, 0xFEFFu, as);
    for(const char32_t one : text)
    {
        const std::uint32_t point = static_cast<std::uint32_t>(one);
        if(as.width == 4 || point < 0x10000u)
        {
            put(out, point, as);
            continue;
        }
        put(out, 0xD800u + ((point - 0x10000u) >> 10), as);
        put(out, 0xDC00u + ((point - 0x10000u) & 0x3FFu), as);
    }
    return out;
}

std::u32string around(char32_t first, char32_t second, std::u32string_view tail)
{
    std::u32string text = U"k: a";
    text += first;
    if(second != 0)
        text += second;
    return text += tail;
}

bool refuses_keyless_at(std::string_view document, std::string_view where)
{
    const document_probe::outcome out = document_probe::read(document);
    return !out.parsed && out.failure == meios::yaml_failure::refused && out.messages.size() == 1 &&
            out.messages.front().find("a value with no key at " + std::string(where)) != std::string::npos;
}

}

TEST_CASE("a value with no key refuses at its position in a UTF-16 or UTF-32 document", "[native][yaml]")
{
    for(const encoding &as : {utf16le, utf16be, utf16le_unmarked, utf16be_unmarked, utf32le, utf32be, utf32le_unmarked, utf32be_unmarked})
    {
        INFO("width " << as.width << ", little " << as.little << ", marked " << as.marked);
        CHECK(refuses_keyless_at(encoded(U"b: 1\n: x\n", as), "line 2, column 1"));
        CHECK(refuses_keyless_at(encoded(U"n: é\n: x\n", as), "line 2, column 1"));
    }
}

TEST_CASE("an explicit empty key reads as the null key in a UTF-16 or UTF-32 document", "[native][yaml]")
{
    for(const encoding &as : {utf16le, utf16be, utf32le, utf32be})
    {
        INFO("width " << as.width << ", little " << as.little);
        const document_probe::outcome out = document_probe::read(encoded(U"? \n: x\nb: 1\n", as));
        REQUIRE(out.parsed.has_value());
        CHECK(document_probe::entries_of(*out.parsed) == "None=x,b=1");
    }
}

TEST_CASE("a UTF-16 or UTF-32 document reads the values its UTF-8 spelling reads", "[native][yaml]")
{
    const document_probe::outcome spelled = document_probe::read("name: caf\xC3\xA9 \xF0\x9F\x99\x82\nk: [1, ~]\n");
    REQUIRE(spelled.parsed.has_value());
    for(const encoding &as : {utf16le, utf16be, utf32le, utf32be, utf16le_unmarked, utf32be_unmarked})
    {
        INFO("width " << as.width << ", little " << as.little << ", marked " << as.marked);
        const document_probe::outcome out = document_probe::read(encoded(U"name: café \U0001F642\nk: [1, ~]\n", as));
        REQUIRE(out.parsed.has_value());
        CHECK(*out.parsed == *spelled.parsed);
    }
}

TEST_CASE("an ill-formed UTF-16 document reads as the parser's own conversion reads it", "[native][yaml]")
{
    const std::pair<std::u32string, std::string_view> shapes[] = {
            {around(0xDC00, 0, U"z\n"), "a\xEF\xBF\xBDz"},
            {around(0xD800, 0, U"z\n"), "a\xEF\xBF\xBD\xED\xA0\x80"},
            {around(0xD800, 0xD801, U"z\n"), "a\xEF\xBF\xBD\xEF\xBF\xBD\xED\xA0\x81"},
            {around(0xD800, 0, U""), "a\xEF\xBF\xBD"},
            {around(0x0004, 0, U"z\n"), "a\xEF\xBF\xBDz"},
    };
    for(const std::pair<std::u32string, std::string_view> &one : shapes)
    {
        const document_probe::outcome out = document_probe::read(encoded(one.first, utf16le));
        REQUIRE(out.parsed.has_value());
        CHECK(out.parsed->at("k")->text() == std::string(one.second));
    }
    const document_probe::outcome odd = document_probe::read(encoded(U"k: ab\n", utf16le) + "q");
    REQUIRE(odd.parsed.has_value());
    CHECK(odd.parsed->at("k")->text() == "ab");
}

TEST_CASE("the byte ceiling is charged on a UTF-16 document's bytes before they are decoded", "[native][yaml]")
{
    const std::string document = encoded(U"k: v\n", utf16le);

    CHECK(document_probe::read(document, meios::evaluator_limits{0, 0, document.size()}).parsed.has_value());
    const document_probe::outcome over = document_probe::read(document, meios::evaluator_limits{0, 0, document.size() - 1});
    CHECK_FALSE(over.parsed.has_value());
    CHECK(over.failure == meios::yaml_failure::exhausted);
    CHECK(over.counters.bytes == 0);
}

#endif
