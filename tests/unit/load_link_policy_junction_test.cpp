#include "xacro_include_tree.h"
#include "load_beside_root_fixture.h"
#include "load_link_policy_fixture.h"
#include "load_layer_followed_fixture.h"

#include "meios/io/host_walk.h"

#include <meios/xacro.h>

#include <meios/io/source_stack.h>

#include <meios/diagnostic/diagnostic_code.h>

#include <catch2/catch_test_macros.hpp>

#if defined(_WIN32)

    #include <string>
    #include <cstdlib>
    #include <utility>
    #include <filesystem>
    #include <functional>

namespace
{

using namespace link_policy_fixture;

using row_reader = std::function<level_verdict(const include_tree::tree &, meios::link_policy, const std::string &, const matrix_row &)>;

constexpr matrix_row junction_rows[] = {{false, "secret", "up/secret", false}, {true, "far/d/x", "out/x", false}};

bool ran(const std::string &command)
{
    const std::string quiet = command + " >NUL 2>&1";
    return std::system(quiet.c_str()) == 0;
}

std::string quoted(const std::filesystem::path &path)
{
    return '"' + path.string() + '"';
}

void junction(const std::filesystem::path &target, const std::filesystem::path &link)
{
    INFO(link.string());
    REQUIRE(ran("cmd /c mklink /J " + quoted(link) + " " + quoted(target)));
}

void junction_tree(const include_tree::tree &held)
{
    const std::filesystem::path top = held.root();
    for(const std::string stem : {"secret", "far/d/x"})
        write_readers(held, stem);
    std::filesystem::create_directories(top / "doc");
    junction(top, top / "doc" / "up");
    junction(top / "far" / "d", top / "doc" / "out");
}

level_verdict included(const include_tree::tree &held, meios::link_policy links, const std::string &spelling, const matrix_row &row)
{
    const std::filesystem::path document = held.write("doc/robot.xacro", include_tree::reads_leaf(spelling + ".xacro"));
    meios::source_stack sources;
    const include_tree::expansion_result out = layer_followed::expand_with(document, sources, links, {});
    return verdict_of(out, include_tree::renders_link(out, stem_of(row)));
}

level_verdict meshed(const include_tree::tree &held, meios::link_policy links, const std::string &spelling, const matrix_row &row)
{
    const beside_root_fixture::load_outcome out = load_at(beside_root_fixture::mesh_document(held, spelling + ".stl"), links);
    return verdict_of(out, beside_root_fixture::resolves_to(out, held.root() / (std::string(row.plain) + ".stl")));
}

    #ifdef MEIOS_HAS_YAML
level_verdict loaded(const include_tree::tree &held, meios::link_policy links, const std::string &spelling, const matrix_row &row)
{
    const beside_root_fixture::load_outcome out = load_at(beside_root_fixture::yaml_document(held, "doc/robot.xacro", spelling + ".yaml"), links);
    return verdict_of(out, beside_root_fixture::loads_link(out, stem_of(row)));
}
    #endif

matrix_reader at_row(const include_tree::tree &held, const matrix_row &row, row_reader reader)
{
    return [&held, &row, reader = std::move(reader)](meios::link_policy links, const std::string &spelling) { return reader(held, links, spelling, row); };
}

}

TEST_CASE("a junction beside a document is a link to the link levels", "[io][host][link][junction]")
{
    const include_tree::tree held;
    junction_tree(held);
    const std::filesystem::path doc = held.root() / "doc";
    CHECK(meios::detail::is_link(std::filesystem::symlink_status(doc / "up")));
    CHECK(meios::detail::is_link(std::filesystem::symlink_status(doc / "out")));
    CHECK_FALSE(meios::detail::is_link(std::filesystem::symlink_status(doc)));
}

TEST_CASE("an include, a mesh and an auxiliary document through a junction beside their document are followed only as far as the link level allows",
          "[xacro][include][urdf][load][mesh][yaml][link][junction]")
{
    const include_tree::tree held;
    junction_tree(held);
    const std::string absolute = (held.root() / "doc").generic_string() + "/";
    for(const matrix_row &row : junction_rows)
    {
        const std::string relative(row.spelling);
        require_matrix_row(at_row(held, row, included), "the include written relative", relative, row.followed, true, meios::diagnostic_code::uncontained_asset);
        require_matrix_row(at_row(held, row, included), "the include written absolute", absolute + relative, row.followed, true, meios::diagnostic_code::uncontained_asset);
        require_matrix_row(at_row(held, row, meshed), "the mesh", relative, row.followed, true, meios::diagnostic_code::uncontained_asset);
    #ifdef MEIOS_HAS_YAML
        require_matrix_row(at_row(held, row, loaded), "the auxiliary document", relative, row.followed, true, meios::diagnostic_code::unresolved_asset);
    #endif
    }
}

#endif
