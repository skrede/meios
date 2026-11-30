#include "xacro_include_tree.h"
#include "colcon_install_tree.h"

#include <meios/urdf.h>

#include <meios/diagnostic/diagnostic_code.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstdint>
#include <utility>
#include <filesystem>
#include <string_view>

namespace
{

using load_outcome = meios::expected<meios::load_result, meios::load_error>;

meios::load_options rooted_at(std::vector<std::filesystem::path> roots)
{
    meios::load_options opts;
    opts.package_roots = std::move(roots);
    return opts;
}

std::string only_link(const load_outcome &loaded)
{
    if(!loaded)
        UNSCOPED_INFO(static_cast<std::int32_t>(loaded.error().code) << ": " << loaded.error().message);
    else if(loaded->robot.links.size() == 1)
        return loaded->robot.links.front().name;
    return {};
}

bool refuses(const load_outcome &loaded, meios::diagnostic_code code)
{
    return only_link(loaded).empty() && !loaded.has_value() && loaded.error().code == code;
}

colcon_install::packages pp_and_qq()
{
    return {{"pp", {{"urdf/top.xacro", include_tree::reads_leaf("$(find qq)/urdf/a.xacro")}, {"urdf/c.xacro", include_tree::binds("p_urdf_c")}, {"config/v.yaml", "name: y_v\n"}}},
            {"qq", {{"urdf/a.xacro", include_tree::binds("q_a")}}},
            {"g", {}}};
}

load_outcome load_outside(const include_tree::tree &held, std::string_view body, std::vector<std::filesystem::path> roots)
{
    return meios::load(held.write("doc/robot.xacro", include_tree::robot(body)), rooted_at(std::move(roots)));
}

std::string reading(std::string_view filename)
{
    return include_tree::include(filename) + "<link name=\"${leaf}\"/>";
}

}

TEST_CASE("a find include into another package of a merged symlink install loads through that package's link", "[urdf][load][include][link]")
{
    const include_tree::tree held;
    const std::filesystem::path share = colcon_install::merged(held, pp_and_qq());
    if(share.empty())
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }

    REQUIRE(only_link(meios::load(share / "pp/urdf/top.xacro", rooted_at({share}))) == "q_a");
}

TEST_CASE("a find include linked into sources whose manifest names another package refuses as uncontained", "[urdf][load][include][link]")
{
    const include_tree::tree held;
    const std::filesystem::path share = colcon_install::merged(held, pp_and_qq());
    if(share.empty())
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }
    held.write("src/qq/package.xml", colcon_install::manifest("rr"));

    REQUIRE(refuses(meios::load(share / "pp/urdf/top.xacro", rooted_at({share})), meios::diagnostic_code::uncontained_asset));
}

TEST_CASE("a held find names an included file of a merged symlink install that loads", "[urdf][load][include][link]")
{
    const include_tree::tree held;
    const std::filesystem::path share = colcon_install::merged(held, pp_and_qq());
    if(share.empty())
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }

    REQUIRE(only_link(load_outside(held, "<xacro:property name=\"d\" value=\"$(find pp)\"/>" + reading("${d}/urdf/c.xacro"), {share})) == "p_urdf_c");
}

TEST_CASE("a find climbing into a sibling package of a merged symlink install reads that package's file", "[urdf][load][include][link]")
{
    const include_tree::tree held;
    const std::filesystem::path share = colcon_install::merged(held, pp_and_qq());
    if(share.empty())
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }

    REQUIRE(only_link(load_outside(held, reading("$(find pp)/../qq/urdf/a.xacro"), {share})) == "q_a");
}

TEST_CASE("a find climbing out of its prefix of an isolated symlink install finds nothing there", "[urdf][load][include][link]")
{
    const include_tree::tree held;
    const std::filesystem::path install = colcon_install::isolated(held, pp_and_qq());
    if(install.empty())
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }

    const load_outcome loaded = load_outside(held, reading("$(find pp)/../qq/urdf/a.xacro"), {install / "pp/share", install / "qq/share"});
    REQUIRE(refuses(loaded, meios::diagnostic_code::unresolved_include));
}

TEST_CASE("an installed link into another package's sources refuses as uncontained", "[urdf][load][include][link]")
{
    const include_tree::tree held;
    const std::filesystem::path share = colcon_install::merged(held, pp_and_qq());
    if(share.empty() || !colcon_install::link_file(colcon_install::sources(held, "qq") / "urdf/a.xacro", share / "pp/urdf/evil.xacro"))
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }

    REQUIRE(refuses(load_outside(held, reading("$(find pp)/urdf/evil.xacro"), {share}), meios::diagnostic_code::uncontained_asset));
}

TEST_CASE("an installed link to a file under no package manifest refuses as uncontained", "[urdf][load][include][link]")
{
    const include_tree::tree held;
    const std::filesystem::path share = colcon_install::merged(held, pp_and_qq());
    if(share.empty() || !colcon_install::link_file(held.write("loose/x.xacro", include_tree::binds("loose")), share / "pp/urdf/loose.xacro"))
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }

    REQUIRE(refuses(load_outside(held, reading("$(find pp)/urdf/loose.xacro"), {share}), meios::diagnostic_code::uncontained_asset));
}

TEST_CASE("an installed link to a file the build generated refuses as uncontained", "[urdf][load][include][link]")
{
    const include_tree::tree held;
    const std::filesystem::path share = colcon_install::merged(held, pp_and_qq());
    if(share.empty() || !colcon_install::generated(held, share, "g", "urdf/gen.xacro", include_tree::binds("gen")))
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }

    REQUIRE(refuses(load_outside(held, reading("$(find g)/urdf/gen.xacro"), {share}), meios::diagnostic_code::uncontained_asset));
}

TEST_CASE("a parent step after an installed directory link that names another file than its lexical reading refuses", "[urdf][load][include][link]")
{
    const include_tree::tree held;
    const std::filesystem::path share   = colcon_install::merged(held, pp_and_qq());
    const std::filesystem::path sub     = held.write("src/pp/urdf/sub/kept", "").parent_path();
    const std::filesystem::path lexical = held.write("src/pp/c.xacro", include_tree::binds("p_c"));
    if(share.empty() || !colcon_install::link_directory(sub, share / "pp/linkdir") || !colcon_install::link_file(lexical, share / "pp/c.xacro"))
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }

    const load_outcome loaded = load_outside(held, reading("$(find pp)/linkdir/../c.xacro"), {share});
    if constexpr(include_tree::reduces_parent_lexically)
        REQUIRE(only_link(loaded) == "p_c");
    else
        REQUIRE(refuses(loaded, meios::diagnostic_code::uncontained_asset));
}

#ifdef MEIOS_HAS_YAML
TEST_CASE("an auxiliary document a find names in a merged symlink install loads", "[urdf][load][yaml][link]")
{
    const include_tree::tree held;
    const std::filesystem::path share = colcon_install::merged(held, pp_and_qq());
    if(share.empty())
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }

    REQUIRE(only_link(load_outside(held, "<link name=\"${xacro.load_yaml('$(find pp)/config/v.yaml')['name']}\"/>", {share})) == "y_v");
}
#endif
