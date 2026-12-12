#include "xacro_include_tree.h"

#include <meios/xacro.h>

#include <meios/io/source_stack.h>
#include <meios/io/directory_source.h>

#include <meios/diagnostic/log_sink.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <fstream>
#include <filesystem>
#include <string_view>
#include <initializer_list>

namespace
{

using include_tree::expansion_result;

std::string defines(std::string_view link)
{
    return include_tree::robot("<link name=\"" + std::string(link) + "\"/>");
}

void stage(const include_tree::tree &held, const std::string &directory, std::initializer_list<std::string_view> links)
{
    for(std::string_view link : links)
        held.write(directory + '/' + std::string(link) + ".xacro", defines(link));
}

expansion_result expand_over(meios::source_stack &sources, const include_tree::tree &held, const std::string &filename)
{
    meios::log_sink_f log{ [](auto &&...) {} };
    const std::filesystem::path top = held.write("top.xacro", include_tree::robot(include_tree::include(filename)));
    return include_tree::expand_file(top, sources, log);
}

expansion_result expand_including(const include_tree::tree &held, const std::string &filename)
{
    meios::source_stack sources;
    return expand_over(sources, held, filename);
}

std::vector<std::string> links(const expansion_result &out)
{
    std::vector<std::string> names;
    const std::string_view opening = "<link name=\"";
    const std::string &text        = out.has_value() ? out->document : std::string{};
    for(std::size_t at = text.find(opening); at != std::string::npos; at = text.find(opening, at + 1))
    {
        const std::size_t from = at + opening.size();
        names.push_back(text.substr(from, text.find('"', from) - from));
    }
    return names;
}

std::vector<std::string> included(const include_tree::tree &held, const std::string &filename)
{
    const expansion_result out = expand_including(held, filename);
    INFO(filename << ": " << (out.has_value() ? std::string{} : out.error().message));
    REQUIRE(out.has_value());
    return links(out);
}

using names = std::vector<std::string>;

}

TEST_CASE("an include filename holding a wildcard includes every file it matches in code-point order", "[xacro][include][glob]")
{
    const include_tree::tree held;
    stage(held, "inc", { "b", "a", "Z", "_", "a0" });
    std::ofstream(held.root() / "inc" / std::filesystem::path(u8"é.xacro"), std::ios::binary) << defines("\xC3\xA9");
    held.write("inc/notes.txt", defines("notes"));
    CHECK(included(held, "inc/*.xacro") == names{ "Z", "_", "a", "a0", "b", "\xC3\xA9" });
}

TEST_CASE("a file named exactly as written is included even when its name holds glob characters", "[xacro][include][glob]")
{
    const include_tree::tree held;
    stage(held, "inc", { "a[1]", "a1" });
    CHECK(included(held, "inc/a[1].xacro") == names{ "a[1]" });
}

TEST_CASE("a file named exactly as written with a wildcard in its name is included alone", "[xacro][include][glob]")
{
#if defined(_WIN32)
    SKIP("Windows forbids '*' and '?' in a file name");
#endif
    const include_tree::tree held;
    stage(held, "inc", { "a*", "a?", "ab" });
    CHECK(included(held, "inc/a*.xacro") == names{ "a*" });
    CHECK(included(held, "inc/a?.xacro") == names{ "a?" });
}

TEST_CASE("a question mark matches one character and a star any run in an include filename", "[xacro][include][glob]")
{
    const include_tree::tree held;
    stage(held, "inc", { "a", "a1", "ab", "abc" });
    CHECK(included(held, "inc/a?.xacro") == names{ "a1", "ab" });
    CHECK(included(held, "inc/a*.xacro") == names{ "a", "a1", "ab", "abc" });
}

TEST_CASE("a wildcard does not match a name opening with a dot", "[xacro][include][glob]")
{
    const include_tree::tree held;
    stage(held, "inc", { ".hidden", "shown" });
    CHECK(included(held, "inc/*.xacro") == names{ "shown" });
    CHECK(included(held, "inc/.*.xacro") == names{ ".hidden" });
}

TEST_CASE("matches under a wildcard directory are included in the platform's full-path order", "[xacro][include][glob]")
{
    const include_tree::tree held;
    stage(held, "d1", { "z" });
    stage(held, "d2", { "a" });
    stage(held, "d10", { "m" });
#if defined(_WIN32)
    CHECK(included(held, "d*/*.xacro") == names{ "m", "z", "a" });
#else
    CHECK(included(held, "d*/*.xacro") == names{ "z", "m", "a" });
#endif
}

TEST_CASE("a find-led filename is globbed after the find", "[xacro][include][glob]")
{
    meios::log_sink_f log{ [](auto &&...) {} };
    const include_tree::tree held;
    stage(held, "root/p/urdf", { "c" });
    meios::source_stack sources{ meios::directory_source{ held.root() / "root", log } };
    const expansion_result out = expand_over(sources, held, "$(find p)/urdf/c.xac?o");
    INFO((out.has_value() ? std::string{} : out.error().message));
    CHECK(links(out) == names{ "c" });
}

TEST_CASE("an absolute filename is globbed from its root", "[xacro][include][glob]")
{
    const include_tree::tree held;
    stage(held, "inc", { "a", "a1", "ab" });
    CHECK(included(held, (held.root() / "inc").generic_string() + "/a?.xacro") == names{ "a1", "ab" });
}
