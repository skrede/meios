#include "meios/xacro/glob_match.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <cstdint>

using meios::detail::glob_match;
using meios::detail::has_glob_magic;

TEST_CASE("a question mark matches one character and a star any run", "[xacro][glob]")
{
    CHECK(glob_match("a?.xacro", "a1.xacro"));
    CHECK(glob_match("a?.xacro", "a\xC3\xA9.xacro"));
    CHECK_FALSE(glob_match("a?.xacro", "a.xacro"));
    CHECK_FALSE(glob_match("a?.xacro", "a12.xacro"));
    CHECK(glob_match("a*.xacro", "a.xacro"));
    CHECK(glob_match("a*.xacro", "abc.xacro"));
    CHECK(glob_match("a**.xacro", "a.xacro"));
    CHECK(glob_match("a**.xacro", "abc.xacro"));
    CHECK_FALSE(glob_match("a**.xacro", "b.xacro"));
    CHECK(glob_match("?", "\xFF"));
    CHECK_FALSE(glob_match("\xFE", "\xFF"));
}

TEST_CASE("a bracket class matches by membership, range and negation", "[xacro][glob]")
{
    CHECK(glob_match("[ab]", "a"));
    CHECK(glob_match("[ab]", "b"));
    CHECK_FALSE(glob_match("[ab]", "c"));
    CHECK(glob_match("[!ab]", "c"));
    CHECK_FALSE(glob_match("[!ab]", "a"));
    CHECK(glob_match("[]a]", "]"));
    CHECK(glob_match("[]a]", "a"));
    CHECK(glob_match("[a-c]", "b"));
    CHECK_FALSE(glob_match("[a-c]", "d"));
    for(const char *name : {"a", "b", "c", "-"})
        CHECK_FALSE(glob_match("[c-a]", name));
    CHECK(glob_match("[a-]", "-"));
    CHECK(glob_match("[a-]", "a"));
    CHECK(glob_match("[^a]", "^"));
    CHECK(glob_match("[^a]", "a"));
    CHECK_FALSE(glob_match("[^a]", "b"));
}

TEST_CASE("an unclosed bracket is a literal character", "[xacro][glob]")
{
    CHECK(glob_match("a[1", "a[1"));
    CHECK_FALSE(glob_match("a[1", "a1"));
    CHECK(glob_match("a[1*", "a[12"));
}

TEST_CASE("case is folded on Windows only", "[xacro][glob]")
{
#if defined(_WIN32)
    CHECK(glob_match("A*.xacro", "a.xacro"));
    CHECK(glob_match("[A-C].xacro", "b.xacro"));
#else
    CHECK_FALSE(glob_match("A*.xacro", "a.xacro"));
    CHECK_FALSE(glob_match("[A-C].xacro", "b.xacro"));
#endif
}

TEST_CASE("only a star, a question mark or a bracket is magic", "[xacro][glob]")
{
    for(const char *text : {"*.xacro", "a?.xacro", "a[1].xacro"})
        CHECK(has_glob_magic(text));
    for(const char *text : {"a].xacro", "a!.xacro", "{a}.xacro"})
        CHECK_FALSE(has_glob_magic(text));
}

TEST_CASE("a run of stars does not backtrack exponentially", "[xacro][glob]")
{
    std::string pattern;
    for(int32_t k = 0; k < 20; ++k)
        pattern += "*a";
    pattern += "b";
    const std::string name(200, 'a');
    CHECK_FALSE(glob_match(pattern, name));
    CHECK(glob_match(pattern, name + "b"));
}
