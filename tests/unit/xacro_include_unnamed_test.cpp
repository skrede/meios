#include "xacro_read_probe.h"
#include "xacro_include_tree.h"

#include <meios/xacro.h>

#include <meios/io/source_stack.h>
#include <meios/io/directory_source.h>

#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/diagnostic_code.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <filesystem>
#include <string_view>

using include_tree::binds;
using include_tree::linked;
using include_tree::reads_leaf;
using include_tree::renders_link;

namespace
{

struct unnamed_read
{
    std::filesystem::path directory;
    meios::link_policy links;
    std::vector<std::filesystem::path> roots;
};

include_tree::expansion_result expand_unnamed(std::string_view text, const unnamed_read &read, meios::source_stack &sources, meios::log_sink &log)
{
    meios::include_options includes;
    includes.unnamed_document_directory = read.directory;
    includes.outside_links              = read.links;
    meios::eval_scope scope;
    return meios::expand(text, scope, sources, {}, meios::expansion_limits{}, meios::eval_policy::fail, {}, log, includes, read.roots);
}

}

TEST_CASE("a relative include in a document expanded under no name and no directory refuses, whatever the working directory or a configured source holds",
          "[xacro][structural][include][unnamed]")
{
    const include_tree::tree held;
    held.write("cwd/leaf.xacro", binds("from_cwd"));
    held.write("root/leaf.xacro", binds("from_root"));
    std::vector<xacro_probe::captured> records;
    meios::log_sink_f log{xacro_probe::recorder{records}};
    meios::source_stack sources{meios::directory_source{held.root() / "root", log}};

    const include_tree::working_directory here(held.root() / "cwd");
    const include_tree::expansion_result out = expand_unnamed(reads_leaf("leaf.xacro"), {{}, meios::link_policy::contained, {held.root() / "root"}}, sources, log);

    REQUIRE_FALSE(out.has_value());
    REQUIRE(out.error().code == meios::diagnostic_code::unresolved_include);
    REQUIRE(out.error().message == "xacro:include could not resolve \"leaf.xacro\": the document that writes it has no name and no directory was given for it, so nothing is beside it");
}

TEST_CASE("a relative include in a document expanded under no name is read beside the directory its caller gives", "[xacro][structural][include][unnamed]")
{
    const include_tree::tree held;
    held.write("given/leaf.xacro", binds("from_given"));
    held.write("cwd/leaf.xacro", binds("from_cwd"));
    held.write("root/leaf.xacro", binds("from_root"));
    std::vector<xacro_probe::captured> records;
    meios::log_sink_f log{xacro_probe::recorder{records}};
    meios::source_stack sources{meios::directory_source{held.root() / "root", log}};

    const include_tree::working_directory here(held.root() / "cwd");
    REQUIRE(renders_link(expand_unnamed(reads_leaf("leaf.xacro"), {held.root() / "given", meios::link_policy::contained, {}}, sources, log), "from_given"));
    REQUIRE(xacro_probe::errors(records) == 0);
}

TEST_CASE("an include the given directory's file writes is read beside that file", "[xacro][structural][include][unnamed]")
{
    const include_tree::tree held;
    held.write("given/sub/mid.xacro", reads_leaf("leaf.xacro"));
    held.write("given/sub/leaf.xacro", binds("from_sub"));
    held.write("given/leaf.xacro", binds("from_given"));
    std::vector<xacro_probe::captured> records;
    meios::log_sink_f log{xacro_probe::recorder{records}};
    meios::source_stack sources;

    const std::string top = include_tree::robot(include_tree::include("sub/mid.xacro"));
    REQUIRE(renders_link(expand_unnamed(top, {held.root() / "given", meios::link_policy::contained, {}}, sources, log), "from_sub"));
}

TEST_CASE("a relative include climbing above the given directory refuses", "[xacro][structural][include][unnamed]")
{
    const include_tree::tree held;
    held.write("leaf.xacro", binds("above"));
    std::filesystem::create_directories(held.root() / "given");
    std::vector<xacro_probe::captured> records;
    meios::log_sink_f log{xacro_probe::recorder{records}};
    meios::source_stack sources;

    const include_tree::expansion_result out = expand_unnamed(reads_leaf("../leaf.xacro"), {held.root() / "given", meios::link_policy::contained, {}}, sources, log);
    REQUIRE_FALSE(out.has_value());
    REQUIRE(out.error().code == meios::diagnostic_code::xacro_structural_error);
    REQUIRE(out.error().message.find("climbs above") != std::string::npos);
}

TEST_CASE("a link in the given directory that leads out of every admitting directory refuses as uncontained", "[xacro][structural][include][unnamed]")
{
    const include_tree::tree held;
    held.write("outside/leaf.xacro", binds("outside"));
    std::filesystem::create_directories(held.root() / "given");
    if(!linked(held.root() / "outside" / "leaf.xacro", held.root() / "given" / "leaf.xacro"))
        SKIP("symlinks unavailable");
    std::vector<xacro_probe::captured> records;
    meios::log_sink_f log{xacro_probe::recorder{records}};
    meios::source_stack sources;

    const include_tree::expansion_result out = expand_unnamed(reads_leaf("leaf.xacro"), {held.root() / "given", meios::link_policy::contained, {}}, sources, log);
    REQUIRE_FALSE(out.has_value());
    REQUIRE(out.error().code == meios::diagnostic_code::uncontained_asset);
}

TEST_CASE("a followed link in the given directory is read where it leads", "[xacro][structural][include][unnamed]")
{
    const include_tree::tree held;
    held.write("outside/leaf.xacro", binds("outside"));
    held.write("cwd/leaf.xacro", binds("from_cwd"));
    std::filesystem::create_directories(held.root() / "given");
    if(!linked(held.root() / "outside" / "leaf.xacro", held.root() / "given" / "leaf.xacro"))
        SKIP("symlinks unavailable");
    std::vector<xacro_probe::captured> records;
    meios::log_sink_f log{xacro_probe::recorder{records}};
    meios::source_stack sources;

    const include_tree::working_directory here(held.root() / "cwd");
    REQUIRE(renders_link(expand_unnamed(reads_leaf("leaf.xacro"), {held.root() / "given", meios::link_policy::any, {}}, sources, log), "outside"));
}

TEST_CASE("an absolute include under a configured package root is read by a document expanded under no name with a directory given", "[xacro][structural][include][unnamed]")
{
    const include_tree::tree held;
    const std::filesystem::path leaf = held.write("root/leaf.xacro", binds("rooted"));
    std::filesystem::create_directories(held.root() / "given");
    std::vector<xacro_probe::captured> records;
    meios::log_sink_f log{xacro_probe::recorder{records}};
    meios::source_stack sources;

    const unnamed_read read{held.root() / "given", meios::link_policy::contained, {held.root() / "root"}};
    REQUIRE(renders_link(expand_unnamed(reads_leaf(leaf.string()), read, sources, log), "rooted"));
}

TEST_CASE("an absolute include inside the directory given for a document expanded under no name is read, and refuses with no directory given", "[xacro][structural][include][unnamed]")
{
    const include_tree::tree held;
    const std::filesystem::path leaf = held.write("given/leaf.xacro", binds("given_leaf"));
    std::vector<xacro_probe::captured> records;
    meios::log_sink_f log{xacro_probe::recorder{records}};
    meios::source_stack sources;

    REQUIRE(renders_link(expand_unnamed(reads_leaf(leaf.string()), {held.root() / "given", meios::link_policy::contained, {}}, sources, log), "given_leaf"));
    const include_tree::expansion_result out = expand_unnamed(reads_leaf(leaf.string()), {{}, meios::link_policy::contained, {}}, sources, log);
    REQUIRE_FALSE(out.has_value());
    REQUIRE(out.error().code == meios::diagnostic_code::uncontained_asset);
}

TEST_CASE("a named document reads beside itself whatever directory is given for an unnamed one", "[xacro][structural][include][unnamed]")
{
    const include_tree::tree held;
    held.write("given/leaf.xacro", binds("from_given"));
    const std::filesystem::path top = held.write("doc/top.xacro", reads_leaf("leaf.xacro"));
    std::vector<xacro_probe::captured> records;
    meios::log_sink_f log{xacro_probe::recorder{records}};
    meios::source_stack sources;

    meios::include_options includes;
    includes.unnamed_document_directory = held.root() / "given";
    meios::eval_scope scope;
    const include_tree::expansion_result out = meios::expand(include_tree::read_file(top), scope, sources, top, meios::expansion_limits{}, meios::eval_policy::fail, {}, log, includes);
    REQUIRE_FALSE(out.has_value());
    REQUIRE(out.error().code == meios::diagnostic_code::unresolved_include);
}
