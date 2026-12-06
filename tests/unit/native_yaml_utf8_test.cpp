#include "wide_text.h"
#include "document_probe.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <cstddef>
#include <cstdint>
#include <string_view>

#ifdef MEIOS_TEST_HAS_YAML

namespace
{

struct ill_formed
{
    std::string_view bytes;
    std::u32string_view read_as;
    std::string value;
};

constexpr std::string_view fffd = "\xEF\xBF\xBD";

std::string replaced(std::string_view before, std::int32_t count, std::string_view after)
{
    std::string out(before);
    for(std::int32_t at = 0; at < count; ++at)
        out += fffd;
    return out += after;
}

}

TEST_CASE("ill-formed UTF-8 reads as U+FFFD for each maximal subpart, as the same text in UTF-16 reads", "[native][yaml]")
{
    const std::string sample = "a" + replaced("", 3, "b") + replaced("", 1, "c") + replaced("", 2, "d");
    const ill_formed rows[]  = {
            {"\x61\xF1\x80\x80\xE1\x80\xC2\x62\x80\x63\x80\xBF\x64\n", U"a\uFFFD\uFFFD\uFFFDb\uFFFDc\uFFFD\uFFFDd\n", sample},
            {"x\xC0\xAFy\n", U"x\uFFFD\uFFFDy\n", replaced("x", 2, "y")},
            {"a\xED\xA0\x80"
             "b\n",
             U"a\uFFFD\uFFFD\uFFFDb\n", replaced("a", 3, "b")},
            {"a\xF4\x90\x80\x80"
             "b\n",
             U"a\uFFFD\uFFFD\uFFFD\uFFFDb\n", replaced("a", 4, "b")},
            {"a\xF0\x9F\x99z\n", U"a\uFFFDz\n", replaced("a", 1, "z")},
            {"a\xE1\x80", U"a\uFFFD", replaced("a", 1, "")},
    };
    for(const ill_formed &row : rows)
    {
        INFO("value [" << row.value << "]");
        const document_probe::outcome out  = document_probe::read("k: " + std::string(row.bytes));
        const document_probe::outcome wide = document_probe::read(wide_text::encoded(U"k: " + std::u32string(row.read_as), wide_text::utf16le));
        REQUIRE(out.parsed.has_value());
        REQUIRE(wide.parsed.has_value());
        CHECK(out.parsed->at("k")->text() == row.value);
        CHECK(*out.parsed == *wide.parsed);
    }
    const document_probe::outcome formed = document_probe::read("k: caf\xC3\xA9\xF0\x9F\x99\x82\n");
    REQUIRE(formed.parsed.has_value());
    CHECK(formed.parsed->at("k")->text() == "caf\xC3\xA9\xF0\x9F\x99\x82");
}

TEST_CASE("a final UTF-16 or UTF-32 unit cut short reads as U+FFFD, as a truncated UTF-8 sequence reads, marked or unmarked", "[native][yaml]")
{
    using namespace wide_text;
    const document_probe::outcome spelled = document_probe::read("k: v\xC3");
    REQUIRE(spelled.parsed.has_value());
    CHECK(spelled.parsed->at("k")->text() == replaced("v", 1, ""));
    for(const encoding &as : {utf16le, utf16be, utf32le, utf32be, utf16le_unmarked, utf16be_unmarked, utf32le_unmarked, utf32be_unmarked})
        for(std::size_t cut = 1; cut < as.width; ++cut)
        {
            INFO("width " << as.width << ", little " << as.little << ", marked " << as.marked << ", bytes cut short " << cut);
            const document_probe::outcome out = document_probe::read(encoded(U"k: v", as) + std::string(cut, 'x'));
            REQUIRE(out.parsed.has_value());
            CHECK(*out.parsed == *spelled.parsed);
        }
    const document_probe::outcome half   = document_probe::read(encoded(U"k", utf16le) + ":");
    const document_probe::outcome narrow = document_probe::read("k\xC3");
    REQUIRE(half.parsed.has_value());
    REQUIRE(narrow.parsed.has_value());
    CHECK(half.parsed->text() == replaced("k", 1, ""));
    CHECK(*half.parsed == *narrow.parsed);
    const document_probe::outcome high = document_probe::read(encoded(U"k: v", utf16le) + std::string("\x00\xD8x", 3));
    REQUIRE(high.parsed.has_value());
    CHECK(high.parsed->at("k")->text() == replaced("v", 2, ""));
}

#endif
