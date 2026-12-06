#include "xacro_include_tree.h"
#include "load_link_policy_fixture.h"
#include "load_layer_followed_fixture.h"

#include <meios/xacro.h>

#include <meios/diagnostic/diagnostic_code.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <cstddef>
#include <filesystem>
#include <string_view>

namespace
{

using namespace link_policy_fixture;

struct level_row
{
    bool followed;
    std::string_view binds;
    std::string_view spelling;
};

constexpr level_row descending_rows[] = {
        {false, "secret", "ws/up/secret.xacro"},
        {true, "x", "ws/out/x.xacro"},
};

constexpr level_row climbing_rows[] = {
        {false, "secret", "ws/l/../secret.xacro"},
        {true, "x", "ws/out/../d/x.xacro"},
        {false, "sib", "ws/out/../sib.xacro"},
        {false, "passed", "ws/up/m/../sub/passed.xacro"},
};

void require_level(const std::filesystem::path &top, const std::filesystem::path &ws, meios::link_policy links, const level_row &row)
{
    INFO(level_names[static_cast<std::size_t>(links)]);
    const include_tree::expansion_result out = layer_followed::expand_following(top, ws, links);
    if(links == meios::link_policy::any || (links == meios::link_policy::follow && row.followed))
        CHECK(include_tree::renders_link(out, row.binds));
    else
        layer_followed::require_refused(out, meios::diagnostic_code::uncontained_asset);
}

void require_row(const include_tree::tree &held, const level_row &row, bool walked)
{
    const std::string spelling = held.root().generic_string() + "/" + std::string(row.spelling);
    INFO(spelling);
    const std::filesystem::path top = layer_followed::reading(held, spelling);
    for(const meios::link_policy links : levels)
        if(walked)
            require_level(top, held.root() / "ws", links, row);
        else
            CHECK_FALSE(layer_followed::expand_following(top, held.root() / "ws", links).has_value());
}

}

TEST_CASE("an include under a directory layer is followed through a link only as far as the link level allows", "[xacro][include][layer][link]")
{
    const include_tree::tree held;
    if(!link_tree(held))
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }
    for(const level_row &row : descending_rows)
        require_row(held, row, true);
    for(const level_row &row : climbing_rows)
        require_row(held, row, !include_tree::reduces_parent_lexically);
}
