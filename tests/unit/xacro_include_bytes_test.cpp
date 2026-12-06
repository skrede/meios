#include "xacro_include_tree.h"

#include <meios/xacro.h>

#include <meios/io/source_stack.h>
#include <meios/io/memory_source.h>
#include <meios/io/directory_source.h>

#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/diagnostic_code.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <sstream>
#include <utility>
#include <filesystem>

namespace
{

using expansion_result = meios::expected<meios::expansion, meios::expansion_error>;

meios::memory_source memory_holding_a(meios::log_sink &log)
{
    meios::memory_source memory{ log };
    memory.add("p", "urdf/a.xacro", include_tree::robot("<link name=\"memory_a\"/>"));
    return memory;
}

expansion_result expand_over(meios::source_stack &sources, const include_tree::tree &held, const std::string &filename, meios::log_sink &log)
{
    return include_tree::expand_text(include_tree::robot("\n" + include_tree::include(filename)), held.root() / "doc" / "top.xacro", sources, log);
}

expansion_result expand_from_memory(const std::string &filename)
{
    meios::log_sink_f log{ [](auto &&...) {} };
    const include_tree::tree held;
    meios::source_stack sources{ memory_holding_a(log) };
    return expand_over(sources, held, filename, log);
}

struct overlay_run
{
    expansion_result out;
    std::string heard;
};

overlay_run expand_over_directory(const std::string &memory_file, const std::string &body)
{
    std::ostringstream heard;
    meios::log_sink_s log{ heard };
    const include_tree::tree held;
    held.write("root/p/urdf/a.xacro", include_tree::robot("<link name=\"directory_a\"/>"));
    held.write("root/purdf/a.xacro", include_tree::robot("<link name=\"directory_purdf\"/>"));
    std::filesystem::create_directories(held.root() / "root" / "p" / "sub");
    meios::memory_source memory{ log };
    memory.add("p", memory_file, include_tree::robot("<link name=\"memory_a\"/>"));
    meios::source_stack sources{ std::move(memory), meios::directory_source{ held.root() / "root", log } };
    expansion_result out = include_tree::expand_text(include_tree::robot("\n" + body), held.root() / "doc" / "top.xacro", sources, log);
    return { std::move(out), heard.str() };
}

}

TEST_CASE("a memory layer still serves a find's package as the filename's first token", "[xacro][include][bytes]")
{
    for(const char *filename : { "$(find p)/urdf/a.xacro", "$(find  p)/urdf/a.xacro" })
    {
        INFO("filename: " << filename);
        CHECK(include_tree::renders_link(expand_from_memory(filename), "memory_a"));
    }
}

TEST_CASE("a memory layer's find composed with text or nested in a span refuses naming the package", "[xacro][include][bytes]")
{
    for(const char *filename : { "$(find p)urdf/a.xacro", "x$(find p)/urdf/a.xacro", "${'$(find p)'}/urdf/a.xacro" })
    {
        INFO("filename: " << filename);
        const expansion_result out = expand_from_memory(filename);
        REQUIRE_FALSE(out.has_value());
        INFO(out.error().message);
        CHECK(out.error().code == meios::diagnostic_code::unresolved_include);
        CHECK(out.error().message.find("$(find p) names no directory") != std::string::npos);
        CHECK(out.error().loc.line == 2);
    }
}

TEST_CASE("a memory layer's filename holding a second find refuses naming the leading-find rule as its cause here", "[xacro][include][bytes]")
{
    const expansion_result out = expand_from_memory("$(find p)/$(find p)/urdf/a.xacro");
    REQUIRE_FALSE(out.has_value());
    INFO(out.error().message);
    CHECK(out.error().code == meios::diagnostic_code::unresolved_include);
    CHECK(out.error().message.find("followed by a separator") != std::string::npos);
}

TEST_CASE("a memory layer's find of a package it does not hold refuses as an unresolved include", "[xacro][include][bytes]")
{
    const expansion_result out = expand_from_memory("$(find nopkg)/a.xacro");
    REQUIRE_FALSE(out.has_value());
    CHECK(out.error().code == meios::diagnostic_code::unresolved_include);
}

TEST_CASE("a memory layer above the directory layer that answers a find serves the file it holds", "[xacro][include][bytes]")
{
    for(const char *filename : { "$(find p)/urdf/a.xacro", "package://p/urdf/a.xacro", "$(find p)/urdf/./a.xacro" })
    {
        INFO("filename: " << filename);
        const overlay_run run = expand_over_directory("urdf/a.xacro", include_tree::include(filename));
        INFO(run.heard);
        CHECK(include_tree::renders_link(run.out, "memory_a"));
        CHECK_FALSE(include_tree::renders_link(run.out, "directory_a"));
        CHECK(run.heard.find("\"p/urdf/a.xacro\" also resolved by lower-precedence layer 1; shadowed") != std::string::npos);
    }
}

TEST_CASE("a memory layer above the directory layer that answers a find leaves a file it does not hold to that directory", "[xacro][include][bytes]")
{
    const overlay_run run = expand_over_directory("urdf/other.xacro", include_tree::include("$(find p)/urdf/a.xacro"));
    INFO(run.heard);
    CHECK(include_tree::renders_link(run.out, "directory_a"));
}

TEST_CASE("a find nested in a span reads the directory layer's file under a memory layer above it that holds the file too", "[xacro][include][bytes]")
{
    const overlay_run run = expand_over_directory("urdf/a.xacro", include_tree::include("${'$(find p)'}/urdf/a.xacro"));
    INFO(run.heard);
    CHECK(include_tree::renders_link(run.out, "directory_a"));
    CHECK_FALSE(include_tree::renders_link(run.out, "memory_a"));
}

TEST_CASE("a composed find and a find whose rest climbs leave the file to the find's layer under a memory layer above it", "[xacro][include][bytes]")
{
    const overlay_run composed = expand_over_directory("urdf/a.xacro", include_tree::include("$(find p)urdf/a.xacro"));
    INFO(composed.heard);
    CHECK(include_tree::renders_link(composed.out, "directory_purdf"));
    const overlay_run climbing = expand_over_directory("urdf/a.xacro", include_tree::include("$(find p)/sub/../urdf/a.xacro"));
    INFO(climbing.heard);
    CHECK(include_tree::renders_link(climbing.out, "directory_a"));
    CHECK_FALSE(include_tree::renders_link(climbing.out, "memory_a"));
}

TEST_CASE("a held find reads the directory layer's file under a memory layer above it that holds the file too", "[xacro][include][bytes]")
{
    const overlay_run run = expand_over_directory("urdf/a.xacro", "<xacro:property name=\"d\" value=\"$(find p)\"/>" + include_tree::include("${d}/urdf/a.xacro"));
    INFO(run.heard);
    CHECK(include_tree::renders_link(run.out, "directory_a"));
    CHECK_FALSE(include_tree::renders_link(run.out, "memory_a"));
}

TEST_CASE("a memory layer's package include holding a parent step after a missing directory reads the file it holds", "[xacro][include][bytes]")
{
    for(const std::string filename : { "package://p/sub/../urdf/a.xacro", "package://p/urdf/sub/../a.xacro" })
        for(const std::string optional : { "", " optional=\"true\"" })
        {
            INFO("filename: " << filename << optional);
            meios::log_sink_f log{ [](auto &&...) {} };
            const include_tree::tree held;
            meios::source_stack sources{ memory_holding_a(log) };
            const std::string body = "<xacro:include filename=\"" + filename + '"' + optional + "/>";
            CHECK(include_tree::renders_link(include_tree::expand_text(include_tree::robot("\n" + body), held.root() / "doc" / "top.xacro", sources, log), "memory_a"));
        }
}
