#include "xacro_include_tree.h"

#include <meios/xacro.h>

#include <meios/io/source_stack.h>
#include <meios/io/package_source.h>
#include <meios/io/resolved_asset.h>
#include <meios/io/directory_source.h>

#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/diagnostic_code.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <optional>
#include <filesystem>
#include <string_view>

namespace
{

using include_tree::expansion_result;

using paths = std::vector<std::filesystem::path>;

// Serves a package file from a second tree where the first lacks it, as an overlaid workspace does.
struct overlaid
{
    paths roots;

    static meios::capability_descriptor capabilities()
    {
        return { meios::source_kind::directory, false };
    }

    std::optional<meios::resolved_asset> locate(std::string_view package, std::string_view relative)
    {
        for(const std::filesystem::path &root : roots)
            if(std::filesystem::exists(root / package / relative))
                return meios::resolved_asset{ root / package / relative, root, std::filesystem::path(package) / relative, root / package / relative };
        return std::nullopt;
    }
};

expansion_result expand_through(const std::filesystem::path &document, meios::source_stack &sources, const paths &package_roots, meios::log_sink &log)
{
    meios::eval_scope scope;
    return meios::expand(include_tree::read_file(document), scope, sources, document, meios::expansion_limits{}, meios::eval_policy::fail, {}, log,
                         meios::include_options{}, package_roots);
}

expansion_result expand_find(const std::filesystem::path &document, const paths &layers, const paths &package_roots)
{
    meios::log_sink_f log{ [](auto &&...) {} };
    meios::source_stack sources;
    for(const std::filesystem::path &root : layers)
        sources.push_back(meios::source_handle(meios::directory_source{ root, log }));
    return expand_through(document, sources, package_roots, log);
}

std::filesystem::path including(const include_tree::tree &held, const std::string &filename)
{
    return held.write("doc/top.xacro", include_tree::reads_leaf(filename));
}

std::filesystem::path packages(const include_tree::tree &held)
{
    held.write("R/p/urdf/c.xacro", include_tree::binds("p_urdf_c"));
    held.write("R/p/c.xacro", include_tree::binds("p_c"));
    held.write("R/q/a.xacro", include_tree::binds("q_a"));
    return held.root() / "R";
}

void require_refused(const expansion_result &out, meios::diagnostic_code code)
{
    REQUIRE_FALSE(out.has_value());
    INFO(out.error().message);
    CHECK(out.error().code == code);
}

}

TEST_CASE("a find followed by a parent step reads the file it lands on inside a package root", "[xacro][include][find][landing]")
{
    const include_tree::tree held;
    const std::filesystem::path root = packages(held);

    CHECK(include_tree::renders_link(expand_find(including(held, "$(find p)/../q/a.xacro"), { root }, { root }), "q_a"));
}

TEST_CASE("a parent step inside a find's directory reads the file it lands on", "[xacro][include][find][landing]")
{
    const include_tree::tree held;
    const std::filesystem::path root = packages(held);

    CHECK(include_tree::renders_link(expand_find(including(held, "$(find p)/urdf/../c.xacro"), { root }, {}), "p_c"));
}

TEST_CASE("a find through a directory layer with no package root reads a file inside the directory it located", "[xacro][include][find][landing]")
{
    const include_tree::tree held;
    const std::filesystem::path root = packages(held);

    CHECK(include_tree::renders_link(expand_find(including(held, "$(find p)/urdf/c.xacro"), { root }, {}), "p_urdf_c"));
}

TEST_CASE("a climb out of a find's directory with no package root admitting the landing refuses as uncontained", "[xacro][include][find][landing]")
{
    const include_tree::tree held;
    const std::filesystem::path root = packages(held);

    const expansion_result out = expand_find(including(held, "$(find p)/../q/a.xacro"), { root }, {});
    CHECK_FALSE(include_tree::renders_link(out, "q_a"));
    require_refused(out, meios::diagnostic_code::uncontained_asset);
}

TEST_CASE("a document a find led to keeps its serving layer, which answers a sibling only that layer holds", "[xacro][include][find][landing]")
{
    const include_tree::tree held;
    held.write("R/p/urdf/top.xacro", include_tree::robot(include_tree::include("c.xacro")));
    held.write("O/p/urdf/c.xacro", include_tree::binds("overlay_c"));

    meios::log_sink_f log{ [](auto &&...) {} };
    meios::source_stack sources{ overlaid{ { held.root() / "R", held.root() / "O" } } };
    CHECK(include_tree::renders_link(expand_through(including(held, "$(find p)/urdf/top.xacro"), sources, {}, log), "overlay_c"));
}

TEST_CASE("a find-led link out of the directory the find located refuses as uncontained with no package root admitting its target", "[xacro][include][find][landing]")
{
    const include_tree::tree held;
    const std::filesystem::path root = packages(held);
    if(!include_tree::linked(root / "q" / "a.xacro", root / "p" / "urdf" / "a.xacro"))
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }
    require_refused(expand_find(including(held, "$(find p)/urdf/a.xacro"), { root }, {}), meios::diagnostic_code::uncontained_asset);
    CHECK(include_tree::renders_link(expand_find(including(held, "$(find p)/urdf/a.xacro"), { root }, { root }), "q_a"));
}

TEST_CASE("only the first root holding a find's package is read, so a file only a later root's copy holds refuses", "[xacro][include][find][landing]")
{
    const include_tree::tree held;
    held.write("r1/p/c.xacro", include_tree::binds("r1_c"));
    held.write("r2/p/urdf/c.xacro", include_tree::binds("r2_c"));

    const expansion_result out = expand_find(including(held, "$(find p)/urdf/c.xacro"), { held.root() / "r1", held.root() / "r2" }, {});
    CHECK_FALSE(include_tree::renders_link(out, "r2_c"));
    require_refused(out, meios::diagnostic_code::unresolved_include);
    CHECK(out.error().message.find((held.root() / "r1" / "p").string()) != std::string::npos);
}

TEST_CASE("the first root's copy of a find's file is read where both roots hold it", "[xacro][include][find][landing]")
{
    const include_tree::tree held;
    held.write("r1/p/urdf/c.xacro", include_tree::binds("r1_c"));
    held.write("r2/p/urdf/c.xacro", include_tree::binds("r2_c"));

    CHECK(include_tree::renders_link(expand_find(including(held, "$(find p)/urdf/c.xacro"), { held.root() / "r1", held.root() / "r2" }, {}), "r1_c"));
}

TEST_CASE("a trailing separator after a file under a find's directory refuses", "[xacro][include][find][landing]")
{
    const include_tree::tree held;
    const std::filesystem::path root = packages(held);

    const expansion_result out = expand_find(including(held, "$(find p)/urdf/c.xacro/"), { root }, { root });
    CHECK_FALSE(include_tree::renders_link(out, "p_urdf_c"));
    require_refused(out, meios::diagnostic_code::unresolved_include);
}

TEST_CASE("a missing directory before a parent step under a find's directory refuses on POSIX and is read in the package on Windows", "[xacro][include][find][landing]")
{
    const include_tree::tree held;
    const std::filesystem::path root = packages(held);

    const expansion_result out = expand_find(including(held, "$(find p)/nonexist/../c.xacro"), { root }, { root });
    if constexpr(include_tree::reduces_parent_lexically)
        CHECK(include_tree::renders_link(out, "p_c"));
    else
        require_refused(out, meios::diagnostic_code::unresolved_include);
}
