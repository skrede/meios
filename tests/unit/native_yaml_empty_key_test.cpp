#include "document_probe.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <cstddef>
#include <utility>
#include <optional>
#include <string_view>

#ifdef MEIOS_TEST_HAS_YAML

namespace
{

bool refuses_as_mapping_key(std::string_view document)
{
    const document_probe::outcome out = document_probe::read(document);
    return !out.parsed && out.failure == meios::yaml_failure::refused && out.messages.size() == 1
        && out.messages.front().find("a mapping as a mapping key") != std::string::npos;
}

}

TEST_CASE("an explicit empty key reads as the null key beside the other keys", "[native][yaml]")
{
    const document_probe::outcome out = document_probe::read("? \n: from_empty\nk: v\n");

    REQUIRE(out.parsed.has_value());
    CHECK(out.parsed->size() == 2);
    CHECK(out.parsed->at("k")->text() == "v");
    CHECK(out.parsed->at(meios::detail::scalar_key{})->text() == "from_empty");
}

TEST_CASE("an explicit empty key, a tilde key and an explicit tilde key read alike", "[native][yaml]")
{
    const document_probe::outcome tilde = document_probe::read("~: from_empty\nk: v\n");
    REQUIRE(tilde.parsed.has_value());
    for(std::string_view document : { "? \n: from_empty\nk: v\n", "? ~\n: from_empty\nk: v\n" })
    {
        INFO("document [" << document << ']');
        const document_probe::outcome out = document_probe::read(document);
        REQUIRE(out.parsed.has_value());
        CHECK(*out.parsed == *tilde.parsed);
    }
}

TEST_CASE("an explicit empty key holds a collection value under the null key", "[native][yaml]")
{
    const document_probe::outcome out = document_probe::read("? \n: {n: 1}\n");

    REQUIRE(out.parsed.has_value());
    REQUIRE(out.parsed->size() == 1);
    const std::optional<meios::value> held = out.parsed->at(meios::detail::scalar_key{});
    REQUIRE(held.has_value());
    CHECK(document_probe::entries_of(*held) == "n=1");
}

TEST_CASE("an explicit empty key reads in flow, valueless, repeated and nested forms", "[native][yaml]")
{
    const std::pair<std::string_view, std::string_view> shapes[] = {
        { "{? : x}\n", "None=x" },
        { "? \n:\n", "None=None" },
        { "? \n: x\n? \n: y\n", "None=y" },
        { "? \n: &a x\nk: *a\n", "None=x,k=x" },
    };
    for(const std::pair<std::string_view, std::string_view> &one : shapes)
    {
        INFO("document [" << one.first << ']');
        const document_probe::outcome out = document_probe::read(one.first);
        REQUIRE(out.parsed.has_value());
        CHECK(document_probe::entries_of(*out.parsed) == one.second);
    }
    const document_probe::outcome nested = document_probe::read("- ? \n  : e\n  k: v\n");
    REQUIRE(nested.parsed.has_value());
    CHECK(document_probe::entries_of(*nested.parsed->at(std::size_t{ 0 })) == "None=e,k=v");
}

TEST_CASE("a mapping written in key position still refuses as a mapping key", "[native][yaml]")
{
    for(std::string_view document : { "? a: 1\n: x\n", "? {a: 1}\n: x\n", "{? {a: 1} : x}\n",
                                      "? ~: 1\n", "? : x\n", "? \n: x\n: y\n", "b: 1\n? \n  : x\n" })
    {
        INFO("document [" << document << ']');
        CHECK(refuses_as_mapping_key(document));
    }
}

TEST_CASE("a value with no key refuses at its position while an explicit empty key still reads",
          "[native][yaml]")
{
    const std::pair<std::string_view, std::string_view> refused[] = {
        { "? \nb: 1\n: x\n", "line 3, column 1" },
        { "b: 1\n: x\n", "line 2, column 1" },
        { "{b: 1, : x}\n", "line 1, column 8" },
        { "b: 1\nc:\n  : x\n", "line 3, column 3" },
        { "b: 1\nc:\n- : x\n", "line 3, column 3" },
        { "b: 1\nc: [: x]\n", "line 2, column 5" },
        { "\xEF\xBB\xBF" "b: 1\n: x\n", "line 2, column 1" },
    };
    for(const std::pair<std::string_view, std::string_view> &one : refused)
    {
        INFO("document [" << one.first << ']');
        const document_probe::outcome out = document_probe::read(one.first);
        CHECK_FALSE(out.parsed.has_value());
        CHECK(out.failure == meios::yaml_failure::refused);
        REQUIRE(out.messages.size() == 1);
        CHECK(out.messages.front().find("a value with no key at " + std::string(one.second))
              != std::string::npos);
    }
    for(std::string_view document : { "? \n: x\nb: 1\n", "?\nb: 1\n", "b: 1\n? \n: x\n",
                                      "\xEF\xBB\xBF" "b: 1\n? \n: x\n", "{? : x}\n",
                                      "- ? \n  : e\n", "~: x\n" })
    {
        INFO("document [" << document << ']');
        CHECK(document_probe::read(document).parsed.has_value());
    }
}

#endif
