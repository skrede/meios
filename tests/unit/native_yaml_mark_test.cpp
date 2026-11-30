#include "document_probe.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <string_view>

#ifdef MEIOS_TEST_HAS_YAML

namespace
{

constexpr std::string_view mark = "\xEF\xBB\xBF";

std::string marked(std::string_view text)
{
    return std::string(mark) + std::string(text);
}

}

TEST_CASE("a second UTF-8 byte-order mark is read as the first key's text, so a value with no key after it refuses", "[native][yaml]")
{
    CHECK(document_probe::refuses_keyless_at(marked(marked("b: 1\n: x\n")), "line 2, column 1"));

    const document_probe::outcome out = document_probe::read(marked(marked("b: 1\n")));
    REQUIRE(out.parsed.has_value());
    CHECK(document_probe::entries_of(*out.parsed) == marked("b=1"));
}

TEST_CASE("a zero byte right after a UTF-8 byte-order mark is read as UTF-8 text, never as UTF-16", "[native][yaml]")
{
    const std::string_view text("a\0: 1\n", 6);
    const document_probe::outcome as_utf16 = document_probe::read(text);
    REQUIRE(as_utf16.parsed.has_value());
    REQUIRE(as_utf16.parsed->text() == "a\xE2\x80\xBA\xE0\xA8\xB1");

    const document_probe::outcome out = document_probe::read(marked(text));
    CHECK_FALSE(out.parsed.has_value());
    CHECK(out.failure == meios::yaml_failure::refused);
    REQUIRE(out.messages.size() == 1);
    CHECK(out.messages.front().find("the auxiliary document does not parse") != std::string::npos);
}

TEST_CASE("a UTF-8 document reads alike with one byte-order mark and with none", "[native][yaml]")
{
    const document_probe::outcome bare = document_probe::read("b: 1\nc: [1, 2]\n");
    const document_probe::outcome with = document_probe::read(marked("b: 1\nc: [1, 2]\n"));
    REQUIRE(bare.parsed.has_value());
    REQUIRE(with.parsed.has_value());
    CHECK(*with.parsed == *bare.parsed);

    CHECK(document_probe::refuses_keyless_at("b: 1\n: x\n", "line 2, column 1"));
    CHECK(document_probe::refuses_keyless_at(marked("b: 1\n: x\n"), "line 2, column 1"));

    const document_probe::outcome broken        = document_probe::read("k: [1\n");
    const document_probe::outcome broken_marked = document_probe::read(marked("k: [1\n"));
    CHECK(broken.failure == meios::yaml_failure::refused);
    CHECK(broken_marked.failure == meios::yaml_failure::refused);
    REQUIRE(broken.messages.size() == 1);
    CHECK(broken_marked.messages == broken.messages);
}

#endif
