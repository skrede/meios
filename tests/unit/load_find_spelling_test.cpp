#include "xacro_include_tree.h"

#include <meios/io.h>
#include <meios/urdf.h>

#include <meios/diagnostic/log_sink.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <cstdint>
#include <optional>
#include <filesystem>
#include <string_view>

namespace
{

using load_outcome = meios::expected<meios::load_result, meios::load_error>;

load_outcome load_from(const std::filesystem::path &working, const std::filesystem::path &document, const std::filesystem::path &root)
{
    const include_tree::working_directory here(working);
    meios::urdf_load_options opts;
    opts.package_roots = {root};
    return meios::load_urdf(document, opts);
}

std::string only_link(const load_outcome &loaded)
{
    if(!loaded)
    {
        UNSCOPED_INFO(static_cast<std::int32_t>(loaded.error().code) << ": " << loaded.error().message);
        return {};
    }
    return loaded->robot.links.size() == 1 ? loaded->robot.links.front().name : std::string{};
}

std::filesystem::path finds_package(const include_tree::tree &held)
{
    held.write("R/p/urdf/c.xacro", include_tree::binds("found_c"));
    return held.write("doc/robot.xacro", include_tree::robot("<link name=\"$(find p)\"/>"));
}

std::optional<meios::resolved_asset> located_from(const std::filesystem::path &working, const std::filesystem::path &root)
{
    const include_tree::working_directory here(working);
    meios::log_sink silent;
    meios::directory_source source(root, silent);
    return source.locate("p", "urdf/c.xacro");
}

}

TEST_CASE("the find command through a relative package root renders the root as it was configured", "[urdf][load][find]")
{
    const include_tree::tree held;
    const std::filesystem::path document = finds_package(held);

    CHECK(only_link(load_from(held.root(), document, "R")) == "R/p");
}

TEST_CASE("an include the find command leads under a relative or dotted root reads its file", "[urdf][load][find][include]")
{
    const include_tree::tree held;
    finds_package(held);
    const std::filesystem::path document = held.write("doc/top.xacro", include_tree::reads_leaf("$(find p)/urdf/c.xacro"));

    for(const std::filesystem::path &root : {std::filesystem::path{"R"}, held.root() / "." / "R"})
    {
        INFO(root.string());
        CHECK(only_link(load_from(held.root(), document, root)) == "found_c");
    }
}

TEST_CASE("a directory root's hit is looked up absolute and carries the root as it was configured", "[urdf][load][find]")
{
    const include_tree::tree held;
    finds_package(held);

    const std::optional<meios::resolved_asset> relative = located_from(held.root(), "R");
    REQUIRE(relative.has_value());
    REQUIRE(relative->named().has_value());
    CHECK(relative->named()->is_absolute());
    CHECK(relative->path().is_absolute());
    REQUIRE(relative->spelled().has_value());
    CHECK(relative->spelled()->generic_string() == "R/p/urdf/c.xacro");

    const std::filesystem::path dotted                    = held.root() / "." / "R";
    const std::optional<meios::resolved_asset> dotted_hit = located_from(held.root(), dotted);
    REQUIRE(dotted_hit.has_value());
    REQUIRE(dotted_hit->spelled().has_value());
    CHECK(dotted_hit->spelled()->generic_string() == (dotted / "p" / "urdf" / "c.xacro").generic_string());
    CHECK(dotted_hit->named()->generic_string().find("/./") == std::string::npos);
}

TEST_CASE("a document a find reads under a relative root reads beside itself and is named by its absolute path", "[urdf][load][find][include]")
{
    const include_tree::tree held;
    held.write("R/p/urdf/top.xacro", include_tree::reads_leaf("c.xacro"));
    held.write("R/p/urdf/c.xacro", include_tree::binds("beside_top"));
    held.write("R/p/urdf/loop.xacro", include_tree::robot(include_tree::include("$(find p)/urdf/loop.xacro")));
    const std::filesystem::path reads = held.write("doc/reads.xacro", include_tree::robot(include_tree::include("$(find p)/urdf/top.xacro")));
    const std::filesystem::path loops = held.write("doc/loops.xacro", include_tree::robot(include_tree::include("$(find p)/urdf/loop.xacro")));

    CHECK(only_link(load_from(held.root(), reads, "R")) == "beside_top");

    const load_outcome refused = load_from(held.root(), loops, "R");
    REQUIRE_FALSE(refused.has_value());
    INFO(refused.error().message);
    CHECK(refused.error().message.find(std::filesystem::weakly_canonical(held.root() / "R" / "p" / "urdf" / "loop.xacro").string()) != std::string::npos);
}
