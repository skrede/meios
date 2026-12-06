#include "xacro_include_tree.h"
#include "load_link_policy_fixture.h"
#include "load_layer_followed_fixture.h"

#include <meios/diagnostic/diagnostic_code.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <cstddef>
#include <filesystem>

namespace
{

using namespace link_policy_fixture;

void require_include(const include_tree::tree &held, admitting kind, const matrix_row &row)
{
    const std::filesystem::path dir = matrix_directory(held, kind);
    require_matrix_row(
            [&](meios::link_policy links, const std::string &spelling)
            {
                const include_tree::expansion_result out = expand_at(held.write("a/doc/top.xacro", include_tree::reads_leaf(spelling + ".xacro")), kind, dir, links);
                return verdict_of(out, include_tree::renders_link(out, stem_of(row)));
            },
            layer_followed::kind_names[static_cast<std::size_t>(kind)], matrix_spelling(held, kind, row), row.followed, walked_here(row), meios::diagnostic_code::uncontained_asset);
}

}

TEST_CASE("an include under the document's directory or a package root is followed through a link only as far as the link level allows", "[xacro][include][link]")
{
    const include_tree::tree held;
    if(!matrix_tree(held))
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }
    for(const admitting kind : {admitting::document, admitting::root})
        for(const matrix_row &row : matrix_rows)
            require_include(held, kind, row);
}
