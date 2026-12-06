#include "xacro_include_tree.h"
#include "load_beside_root_fixture.h"
#include "load_link_policy_fixture.h"
#include "load_layer_followed_fixture.h"

#include <meios/diagnostic/diagnostic_code.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <cstddef>
#include <filesystem>
#include <string_view>

namespace
{

using namespace link_policy_fixture;

std::string label_of(std::string_view reader, admitting kind)
{
    return std::string(reader) + " under " + std::string(layer_followed::kind_names[static_cast<std::size_t>(kind)]);
}

std::filesystem::path mesh_at(const include_tree::tree &held, const std::string &filename)
{
    return held.write("a/doc/robot.xacro", include_tree::robot("<link name=\"base\"><visual><geometry><mesh filename=\"" + filename + "\"/></geometry></visual></link>"));
}

void require_mesh(const include_tree::tree &held, admitting kind, const matrix_row &row)
{
    const std::filesystem::path dir   = matrix_directory(held, kind);
    const std::filesystem::path plain = held.root() / (std::string(row.plain) + ".stl");
    require_matrix_row(
            [&](meios::link_policy links, const std::string &spelling)
            {
                const beside_root_fixture::load_outcome out = load_at(mesh_at(held, spelling + ".stl"), kind, dir, links);
                return verdict_of(out, beside_root_fixture::resolves_to(out, plain));
            },
            label_of("mesh", kind), matrix_spelling(held, kind, row), row.followed, walked_here(row), meios::diagnostic_code::uncontained_asset);
}

#ifdef MEIOS_HAS_YAML
void require_yaml(const include_tree::tree &held, admitting kind, const matrix_row &row)
{
    const std::filesystem::path dir = matrix_directory(held, kind);
    require_matrix_row(
            [&](meios::link_policy links, const std::string &spelling)
            {
                const beside_root_fixture::load_outcome out = load_at(beside_root_fixture::yaml_document(held, "a/doc/robot.xacro", spelling + ".yaml"), kind, dir, links);
                return verdict_of(out, beside_root_fixture::loads_link(out, stem_of(row)));
            },
            label_of("auxiliary document", kind), matrix_spelling(held, kind, row), row.followed, walked_here(row), meios::diagnostic_code::unresolved_asset);
}
#endif

}

TEST_CASE("a mesh or an auxiliary document under each admitting kind is followed through a link only as far as the link level allows", "[urdf][load][mesh][yaml][link]")
{
    const include_tree::tree held;
    if(!matrix_tree(held))
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }
    for(const admitting kind : {admitting::document, admitting::layer, admitting::root})
        for(const matrix_row &row : matrix_rows)
        {
            require_mesh(held, kind, row);
#ifdef MEIOS_HAS_YAML
            require_yaml(held, kind, row);
#endif
        }
}
