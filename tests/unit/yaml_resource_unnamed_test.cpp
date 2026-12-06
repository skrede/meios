#include "xacro_include_tree.h"
#include "yaml_resource_fixture.h"

#include <meios/xacro/include_options.h>

#include <meios/io/source_stack.h>

#include <meios/diagnostic/log_sink.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <filesystem>
#include <functional>
#include <string_view>
#include <system_error>

using yaml_resource_test::says;
using yaml_resource_test::seed_tree;
using yaml_resource_test::tally;

namespace
{

struct unnamed_fetch
{
    std::filesystem::path directory;
    std::vector<std::filesystem::path> roots;
    meios::link_policy links;
};

meios::text_resource_result fetch_unnamed(const unnamed_fetch &asked, std::string_view spec, const std::filesystem::path &working, tally &counts)
{
    meios::log_sink_f sink{std::ref(counts)};
    meios::source_stack sources;
    meios::include_options includes;
    includes.unnamed_document_directory      = asked.directory;
    includes.outside_links                   = asked.links;
    const meios::text_resource_loader loader = meios::detail::make_yaml_text_loader(sources, asked.roots, sink, meios::default_byte_ceiling, includes);
    const std::filesystem::path saved        = std::filesystem::current_path();
    std::filesystem::current_path(working);
    meios::text_resource_result text = loader(spec, {});
    std::filesystem::current_path(saved);
    return text;
}

bool leaks_outside(const std::filesystem::path &root)
{
    std::error_code error;
    std::filesystem::create_symlink(root / "outside" / "secret.yaml", root / "docs" / "leak.yaml", error);
    return !error;
}

}

TEST_CASE("a document expanded under no name reads an auxiliary document beside the directory its caller gives", "[yaml][resource][unnamed]")
{
    const std::filesystem::path root = seed_tree();
    tally counts;

    const meios::text_resource_result text = fetch_unnamed({root / "docs", {root / "other"}, meios::link_policy::contained}, "cfg.yaml", root / "pkg", counts);
    std::filesystem::remove_all(root);

    REQUIRE(text.value() == std::string("from: docs"));
    REQUIRE(counts.errors == 0);
}

TEST_CASE("a link in the given directory that leads out of every admitting directory refuses", "[yaml][resource][unnamed]")
{
    const std::filesystem::path root = seed_tree();
    if(!leaks_outside(root))
    {
        std::filesystem::remove_all(root);
        SKIP("symlinks unavailable");
    }
    tally counts;

    const meios::text_resource_result text = fetch_unnamed({root / "docs", {}, meios::link_policy::contained}, "leak.yaml", root, counts);
    std::filesystem::remove_all(root);

    REQUIRE_FALSE(text.has_value());
    REQUIRE(text.error() == meios::text_resource_failure::uncontained);
    REQUIRE(says(counts, "outside containment roots"));
}

TEST_CASE("a followed link in the given directory is read where it leads", "[yaml][resource][unnamed]")
{
    const std::filesystem::path root = seed_tree();
    if(!leaks_outside(root))
    {
        std::filesystem::remove_all(root);
        SKIP("symlinks unavailable");
    }
    tally counts;

    const meios::text_resource_result text = fetch_unnamed({root / "docs", {}, meios::link_policy::any}, "leak.yaml", root, counts);
    std::filesystem::remove_all(root);

    REQUIRE(text.value() == std::string("from: outside"));
}

TEST_CASE("with no directory given a relative auxiliary document is read nowhere, even where a configured root holds it", "[yaml][resource][unnamed]")
{
    const std::filesystem::path root = seed_tree();
    tally counts;

    const meios::text_resource_result swept  = fetch_unnamed({{}, {root / "other"}, meios::link_policy::contained}, "cfg.yaml", root / "docs", counts);
    const meios::text_resource_result beside = fetch_unnamed({{}, {}, meios::link_policy::contained}, "cfg.yaml", root / "docs", counts);
    std::filesystem::remove_all(root);

    REQUIRE_FALSE(swept.has_value());
    REQUIRE_FALSE(beside.has_value());
    REQUIRE(says(counts, "could not resolve resource"));
}

TEST_CASE("with no directory given an absolute auxiliary document through a missing directory before a parent step refuses on POSIX and reads on Windows", "[yaml][resource][unnamed]")
{
    const std::filesystem::path root = seed_tree();
    std::filesystem::create_directories(root / "pkg" / "real");
    const unnamed_fetch asked{{}, {root / "pkg"}, meios::link_policy::contained};
    tally missing;
    tally plain;
    tally present;

    const meios::text_resource_result through = fetch_unnamed(asked, (root / "pkg" / "nonexist" / ".." / "cfg.yaml").string(), root, missing);
    const meios::text_resource_result direct  = fetch_unnamed(asked, (root / "pkg" / "cfg.yaml").string(), root, plain);
    const meios::text_resource_result stepped = fetch_unnamed(asked, (root / "pkg" / "real" / ".." / "cfg.yaml").string(), root, present);
    std::filesystem::remove_all(root);

    if constexpr(include_tree::reduces_parent_lexically)
        REQUIRE(through.value() == std::string("from: package"));
    else
    {
        REQUIRE_FALSE(through.has_value());
        REQUIRE(through.error() == meios::text_resource_failure::unreachable);
        REQUIRE(missing.errors == 1);
        REQUIRE(says(missing, "cannot read resource"));
    }
    REQUIRE(direct.value() == std::string("from: package"));
    REQUIRE(stepped.value() == std::string("from: package"));
    REQUIRE(plain.errors + present.errors == 0);
}
