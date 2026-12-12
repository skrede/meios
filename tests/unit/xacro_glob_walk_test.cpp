#include "meios/xacro/glob_walk.h"

#include "xacro_include_tree.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstdint>
#include <fstream>
#include <optional>
#include <filesystem>

namespace
{

using matches = std::optional<std::vector<std::string>>;

bool always()
{
    return true;
}

}

TEST_CASE("a final wildcard component lists the matching names of its directory in code-point order", "[xacro][glob]")
{
    const include_tree::tree files;
    for(const char *name : {"b.xacro", "a.xacro", "Z.xacro", "_.xacro", "a0.xacro", "\xC3\xA9.xacro", "notes.txt"})
        files.write(std::string("inc/") + name, "<robot/>");
    std::filesystem::create_directories(files.root() / "empty");

    CHECK(meios::detail::glob_walk(files.root() / "inc", "*.xacro", always) == matches{{"Z.xacro", "_.xacro", "a.xacro", "a0.xacro", "b.xacro", "\xC3\xA9.xacro"}});
    CHECK(meios::detail::glob_walk(files.root() / "empty", "*.xacro", always) == matches{std::vector<std::string>{}});
    CHECK(meios::detail::glob_walk(files.root() / "missing", "*.xacro", always) == matches{std::vector<std::string>{}});
}

TEST_CASE("a name opening with a dot matches only a component opening with a dot", "[xacro][glob]")
{
    const include_tree::tree files;
    files.write(".hidden.xacro", "<robot/>");
    files.write("shown.xacro", "<robot/>");

    CHECK(meios::detail::glob_walk(files.root(), "*.xacro", always) == matches{{"shown.xacro"}});
    CHECK(meios::detail::glob_walk(files.root(), ".*.xacro", always) == matches{{".hidden.xacro"}});
}

TEST_CASE("a wildcard directory component matches directories only and sorts by the full path", "[xacro][glob]")
{
    const include_tree::tree files;
    files.write("d1/z.xacro", "<robot/>");
    files.write("d2/a.xacro", "<robot/>");
    files.write("d10/m.xacro", "<robot/>");
    files.write("dfile.xacro", "<robot/>");

#if defined(_WIN32)
    CHECK(meios::detail::glob_walk(files.root(), "d*/*.xacro", always) == matches{{"d10/m.xacro", "d1/z.xacro", "d2/a.xacro"}});
#else
    CHECK(meios::detail::glob_walk(files.root(), "d*/*.xacro", always) == matches{{"d1/z.xacro", "d10/m.xacro", "d2/a.xacro"}});
#endif
    CHECK(meios::detail::glob_walk(files.root(), "d*", always) == matches{{"d1", "d10", "d2", "dfile.xacro"}});
}

TEST_CASE("a literal component is walked as written", "[xacro][glob]")
{
    const include_tree::tree files;
    files.write("d1/z.xacro", "<robot/>");
    files.write("out/a.xacro", "<robot/>");
    std::filesystem::create_directories(files.root() / "doc");

    CHECK(meios::detail::glob_walk(files.root(), "d1/*.xacro", always) == matches{{"d1/z.xacro"}});
    CHECK(meios::detail::glob_walk(files.root(), "missing/*.xacro", always) == matches{std::vector<std::string>{}});
    CHECK(meios::detail::glob_walk(files.root() / "doc", "../out/*.xacro", always) == matches{{"../out/a.xacro"}});
    CHECK(meios::detail::glob_walk(files.root(), "d?/missing.xacro", always) == matches{std::vector<std::string>{}});
}

TEST_CASE("the walk stops when its charge refuses", "[xacro][glob]")
{
    const include_tree::tree files;
    for(const char *name : {"a.xacro", "b.xacro", "c.xacro", "d.xacro"})
        files.write(name, "<robot/>");
    int32_t calls            = 0;
    const auto third_refuses = [&calls] { return ++calls < 3; };

    CHECK(meios::detail::glob_walk(files.root(), "*.xacro", third_refuses) == std::nullopt);
    CHECK(calls == 3);
}

TEST_CASE("a name outside the narrow code page is matched by its UTF-8 spelling", "[xacro][glob]")
{
    const include_tree::tree files;
    files.write("a.xacro", "<robot/>");
    const std::filesystem::path named = std::filesystem::path(u8"\u65E5\u672C.xacro");
    std::ofstream(files.root() / named) << "<robot/>";
    const std::string utf8 = "\xE6\x97\xA5\xE6\x9C\xAC.xacro";

    const matches all = meios::detail::glob_walk(files.root(), "*.xacro", always);
    REQUIRE(all);
    REQUIRE(all->size() == 2);
    CHECK(all->front() == "a.xacro");
    const matches led = meios::detail::glob_walk(files.root(), "\xE6\x97\xA5*", always);
    REQUIRE(led);
    REQUIRE(led->size() == 1);
    CHECK((led->front() == utf8 || std::filesystem::path(led->front()) == named));
}
