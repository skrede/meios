#include "xacro_include_tree.h"
#include "xacro_include_optional_fixture.h"

#include <meios/xacro.h>

#include <meios/io/source_stack.h>

#include <meios/diagnostic/level.h>
#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/diagnostic_code.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <algorithm>
#include <filesystem>
#include <system_error>

namespace
{

std::string absolute(const include_tree::tree &held, const std::string &relative)
{
    return (held.root() / relative).generic_string();
}

std::string reads(const std::string &filename)
{
    return include_tree::include(filename) + "<link name=\"${leaf}\"/>";
}

bool linked_directory(const include_tree::tree &held, const std::string &target, const std::string &link)
{
    std::filesystem::create_directories(held.root() / target);
    std::filesystem::create_directories((held.root() / link).parent_path());
    std::error_code ec;
    std::filesystem::create_directory_symlink(held.root() / target, held.root() / link, ec);
    return !ec;
}

include_tree::expansion_result expand_with_roots(const std::filesystem::path &document, const std::vector<std::filesystem::path> &roots)
{
    meios::log_sink silent;
    meios::source_stack sources;
    meios::eval_scope scope;
    return meios::expand(include_tree::read_file(document), scope, sources, document, meios::expansion_limits{}, meios::eval_policy::fail, {}, silent, meios::include_options{}, roots);
}

void skipped(const include_tree::expansion_result &out, const std::vector<heard> &records)
{
    REQUIRE(out.has_value());
    REQUIRE(notes(records) == 1);
    REQUIRE(std::ranges::count(records, meios::level::error, &heard::lvl) == 0);
}

}

TEST_CASE("an include beside its document reads, and an absolute include of a file outside every root refuses as uncontained", "[urdf][xacro][include][containment]")
{
    const include_tree::tree held;
    held.write("doc/leaf.xacro", include_tree::binds("beside"));
    held.write("outside/secret.xacro", include_tree::binds("secret"));
    std::vector<heard> records;

    REQUIRE(include_tree::renders_link(expand_top(held, reads("leaf.xacro"), records), "beside"));
    refuses(expand_top(held, reads(absolute(held, "outside/secret.xacro")), records), records, meios::diagnostic_code::uncontained_asset);
}

TEST_CASE("an include linked beside its document into a configured package root reads", "[urdf][xacro][include][containment][link]")
{
    const include_tree::tree held;
    const std::filesystem::path target   = held.write("pkgs/common.xacro", include_tree::binds("from_root"));
    const std::filesystem::path document = held.write("doc/top.xacro", include_tree::reads_leaf("common.xacro"));
    if(!include_tree::linked(target, held.root() / "doc" / "common.xacro"))
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }

    REQUIRE(include_tree::renders_link(expand_with_roots(document, {held.root() / "pkgs"}), "from_root"));
}

TEST_CASE("an include linked beside its document out of every root refuses as uncontained and no root's copy is read", "[urdf][xacro][include][containment][link]")
{
    const include_tree::tree held;
    const std::filesystem::path target = held.write("outside/common.xacro", include_tree::binds("outside"));
    held.write("root/common.xacro", include_tree::binds("root_copy"));
    std::filesystem::create_directories(held.root() / "doc");
    if(!include_tree::linked(target, held.root() / "doc" / "common.xacro"))
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }
    std::vector<heard> records;

    const include_tree::expansion_result out = expand_top(held, reads("common.xacro"), records);
    REQUIRE_FALSE(include_tree::renders_link(out, "root_copy"));
    refuses(out, records, meios::diagnostic_code::uncontained_asset);
}

TEST_CASE("an absolute include landing under a directory layer's root reads", "[urdf][xacro][include][containment]")
{
    const include_tree::tree held;
    held.write("root/loose.xacro", include_tree::binds("layer_loose"));
    std::vector<heard> records;

    REQUIRE(include_tree::renders_link(expand_top(held, reads(absolute(held, "root/loose.xacro")), records), "layer_loose"));
}

TEST_CASE("a nested include reads a file beside the top-level document by an absolute spelling", "[urdf][xacro][include][containment]")
{
    const include_tree::tree held;
    held.write("doc/beside_top.xacro", include_tree::binds("top_pair"));
    held.write("doc/sub/mid.xacro", include_tree::robot(include_tree::include(absolute(held, "doc/beside_top.xacro"))));
    std::vector<heard> records;

    REQUIRE(include_tree::renders_link(expand_top(held, reads("sub/mid.xacro"), records), "top_pair"));
}

TEST_CASE("an include of a file that does not exist outside every root is a missing include", "[urdf][xacro][include][containment][optional]")
{
    const include_tree::tree held;
    std::vector<heard> records;

    SECTION("spelled absolute")
    {
        const std::string missing = absolute(held, "outside/missing.xacro");
        skipped(expand_top(held, optional_include(missing), records), records);
        records.clear();
        refuses(expand_top(held, include_tree::include(missing), records), records, meios::diagnostic_code::unresolved_include);
    }
    SECTION("through a link beside the document")
    {
        if(!linked_directory(held, "outside", "doc/away"))
        {
            SUCCEED("this host cannot create a symlink");
            return;
        }
        skipped(expand_top(held, optional_include("away/missing.xacro"), records), records);
        records.clear();
        refuses(expand_top(held, include_tree::include("away/missing.xacro"), records), records, meios::diagnostic_code::unresolved_include);
    }
}

TEST_CASE("an optional package include whose missing target leaves its package through a link is skipped, and a required one is a missing include",
          "[urdf][xacro][include][containment][optional][link]")
{
    const include_tree::tree held;
    held.write("root/q/real.xacro", include_tree::binds("q"));
    if(!linked_directory(held, "root/q", "root/p/linked"))
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }
    std::vector<heard> records;

    skipped(expand_top(held, optional_include("package://p/linked/missing.xacro"), records), records);
    records.clear();
    refuses(expand_top(held, include_tree::include("package://p/linked/missing.xacro"), records), records, meios::diagnostic_code::unresolved_include);
}

TEST_CASE("an include whose parent step lands under a configured package root or a layer's root reads", "[urdf][xacro][include][containment]")
{
    const include_tree::tree held;
    held.write("pkgs/common.xacro", include_tree::binds("from_root"));
    held.write("root/loose.xacro", include_tree::binds("layer_loose"));
    const std::filesystem::path document = held.write("doc/top.xacro", include_tree::reads_leaf("../pkgs/common.xacro"));
    std::vector<heard> records;

    REQUIRE(include_tree::renders_link(expand_with_roots(document, {held.root() / "pkgs"}), "from_root"));
    REQUIRE(include_tree::renders_link(expand_top(held, reads("../root/loose.xacro"), records), "layer_loose"));
}

TEST_CASE("an include whose parent step lands on a file outside every root refuses as uncontained at its line, and on nothing is a missing include", "[urdf][xacro][include][containment][optional]")
{
    const include_tree::tree held;
    held.write("outside/secret.xacro", include_tree::binds("secret"));
    std::vector<heard> records;

    const include_tree::expansion_result out = expand_top(held, "\n" + reads("../outside/secret.xacro"), records);
    refuses(out, records, meios::diagnostic_code::uncontained_asset);
    CHECK(out.error().loc.file.filename() == "top.xacro");
    CHECK(out.error().loc.line == 2);
    records.clear();
    skipped(expand_top(held, optional_include("../outside/missing.xacro"), records), records);
    records.clear();
    refuses(expand_top(held, include_tree::include("../outside/missing.xacro"), records), records, meios::diagnostic_code::unresolved_include);
}
