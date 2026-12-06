#include "xacro_include_tree.h"
#include "load_beside_root_fixture.h"
#include "load_link_policy_fixture.h"
#include "load_layer_followed_fixture.h"

#include <meios/xacro.h>

#include <meios/io/source_stack.h>

#include <meios/diagnostic/diagnostic_code.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <cstddef>
#include <filesystem>
#include <string_view>
#include <system_error>

namespace
{

using namespace link_policy_fixture;

struct reach_row
{
    std::string_view spelling;
    bool absolute_reads;
};

constexpr reach_row reach_rows[] = {{"l/../l2/../far", true}, {"out/../l2/../far", false}};

void require_reach(const matrix_reader &read, const std::string &label, const std::string &spelling, bool reads_at_any, bool walked, meios::diagnostic_code code)
{
    INFO(label << ": " << spelling);
    for(const meios::link_policy links : levels)
    {
        INFO(level_names[static_cast<std::size_t>(links)]);
        const level_verdict got = read(links, spelling);
        if(!walked)
        {
            CHECK_FALSE(got.read);
            CHECK(got.refused.has_value());
        }
        else if(links == meios::link_policy::any && reads_at_any)
            CHECK(got.read);
        else
            CHECK(got.refused == code);
    }
}

void require_reaches(const matrix_reader &read, std::string_view reader, const include_tree::tree &held, meios::diagnostic_code code)
{
    const std::string beside = (held.root() / "doc").generic_string() + "/";
    for(const reach_row &row : reach_rows)
    {
        require_reach(read, std::string(reader) + " relative", std::string(row.spelling), true, !include_tree::reduces_parent_lexically, code);
        require_reach(read, std::string(reader) + " absolute", beside + std::string(row.spelling), row.absolute_reads, !include_tree::reduces_parent_lexically, code);
    }
}

level_verdict include_read(const include_tree::tree &held, meios::link_policy links, const std::string &spelling)
{
    const std::filesystem::path document = held.write("doc/robot.xacro", include_tree::reads_leaf(spelling + ".xacro"));
    meios::source_stack sources;
    const include_tree::expansion_result out = layer_followed::expand_with(document, sources, links, {});
    return verdict_of(out, include_tree::renders_link(out, "far"));
}

bool dangling_tree(const include_tree::tree &held)
{
    held.write("root/leaf.xacro", include_tree::binds("fallback"));
    held.write("root/gone/leaf.xacro", include_tree::binds("fallback"));
    held.write("doc/top.xacro", include_tree::reads_leaf("leaf.xacro"));
    held.write("doc/deep.xacro", include_tree::reads_leaf("gone/leaf.xacro"));
    std::error_code ec;
    std::filesystem::create_directory_symlink(held.root() / "outside" / "gone", held.root() / "doc" / "gone", ec);
    return !ec && include_tree::linked(held.root() / "outside" / "leaf.xacro", held.root() / "doc" / "leaf.xacro");
}

void require_missing(const include_tree::tree &held, const std::string &document, const std::string &written)
{
    INFO(written);
    for(const meios::link_policy links : levels)
    {
        INFO(level_names[static_cast<std::size_t>(links)]);
        meios::source_stack sources;
        const include_tree::expansion_result out = layer_followed::expand_with(held.root() / "doc" / document, sources, links, {held.root() / "root"});
        REQUIRE_FALSE(out.has_value());
        INFO(out.error().message);
        CHECK(out.error().code == meios::diagnostic_code::unresolved_include);
        CHECK(out.error().message.starts_with("xacro:include could not resolve \"" + written + '"'));
    }
}

}

TEST_CASE("an include spelled relative beside its document through two links is unbounded at any, while its absolute form keeps its bound", "[xacro][include][link]")
{
    const include_tree::tree held;
    if(!beside_tree(held))
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }
    require_reaches([&held](meios::link_policy links, const std::string &spelling) { return include_read(held, links, spelling); }, "include", held,
                    meios::diagnostic_code::uncontained_asset);
}

TEST_CASE("a mesh or an auxiliary document spelled relative beside its document through two links is unbounded at any, while its absolute form keeps its bound",
          "[urdf][load][mesh][yaml][link]")
{
    const include_tree::tree held;
    if(!beside_tree(held))
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }
    require_reaches(
            [&held](meios::link_policy links, const std::string &spelling)
            {
                const beside_root_fixture::load_outcome out = load_at(beside_root_fixture::mesh_document(held, spelling + ".stl"), links);
                return verdict_of(out, beside_root_fixture::resolves_to(out, held.root() / "e" / "far.stl"));
            },
            "mesh", held, meios::diagnostic_code::uncontained_asset);
#ifdef MEIOS_HAS_YAML
    require_reaches(
            [&held](meios::link_policy links, const std::string &spelling)
            {
                const beside_root_fixture::load_outcome out = load_at(beside_root_fixture::yaml_document(held, "doc/robot.xacro", spelling + ".yaml"), links);
                return verdict_of(out, beside_root_fixture::loads_link(out, "far"));
            },
            "auxiliary document", held, meios::diagnostic_code::unresolved_asset);
#endif
}

TEST_CASE("a dangling include beside its document refuses as a missing include at every link level, never reading a package root's copy", "[xacro][include][link]")
{
    const include_tree::tree held;
    if(!dangling_tree(held))
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }
    require_missing(held, "top.xacro", "leaf.xacro");
    require_missing(held, "deep.xacro", "gone/leaf.xacro");
}
