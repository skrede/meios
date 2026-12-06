#include "xacro_include_tree.h"
#include "load_beside_root_fixture.h"
#include "load_link_policy_fixture.h"
#include "load_layer_followed_fixture.h"

#include "meios/urdf/yaml_resource.h"

#include <meios/xacro.h>

#include <meios/io/source_stack.h>

#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/diagnostic_code.h>
#include <meios/diagnostic/capturing_log_sink.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <optional>
#include <filesystem>
#include <functional>
#include <string_view>

namespace
{

using namespace link_policy_fixture;

struct beside_row
{
    bool followed;
    std::string_view plain;
    std::string_view spelling;
};

constexpr beside_row descending_rows[] = {{false, "secret", "up/secret"}, {true, "far/d/x", "out/x"}};

constexpr beside_row climbing_rows[] = {
        {false, "secret", "l/../secret"},
        {true, "far/d/x", "out/../d/x"},
        {false, "far/sib", "out/../sib"},
        {false, "q/sub/passed", "up/m/../sub/passed"},
};

struct verdict
{
    bool read;
    std::optional<meios::diagnostic_code> refused;
};

using reader = std::function<verdict(meios::link_policy, const beside_row &)>;

std::string named(const beside_row &row)
{
    return std::filesystem::path(row.plain).filename().string();
}

std::string spelled(const beside_row &row, std::string_view extension)
{
    return std::string(row.spelling) + std::string(extension);
}

template<typename Outcome>
verdict judged(const Outcome &out, bool read)
{
    if(!out)
        UNSCOPED_INFO(out.error().message);
    return {read, out ? std::nullopt : std::optional{out.error().code}};
}

void require_row(const reader &read, const beside_row &row, bool walked, meios::diagnostic_code code)
{
    INFO(row.spelling);
    for(const meios::link_policy links : levels)
    {
        INFO(level_names[static_cast<std::size_t>(links)]);
        const verdict got = read(links, row);
        if(!walked)
        {
            CHECK_FALSE(got.read);
            CHECK(got.refused.has_value());
        }
        else if(links == meios::link_policy::any || (links == meios::link_policy::follow && row.followed))
            CHECK(got.read);
        else
            CHECK(got.refused == code);
    }
}

void require_rows(const reader &read, meios::diagnostic_code code)
{
    for(const beside_row &row : descending_rows)
        require_row(read, row, true, code);
    for(const beside_row &row : climbing_rows)
        require_row(read, row, !include_tree::reduces_parent_lexically, code);
}

verdict include_named(const include_tree::tree &held, meios::link_policy links, const beside_row &row)
{
    const std::filesystem::path document = held.write("doc/robot.xacro", include_tree::reads_leaf(spelled(row, ".xacro")));
    meios::source_stack sources;
    const include_tree::expansion_result out = layer_followed::expand_with(document, sources, links, {});
    return judged(out, include_tree::renders_link(out, named(row)));
}

verdict include_unnamed(const include_tree::tree &held, meios::link_policy links, const beside_row &row)
{
    meios::log_sink_f log{[](auto &&...) {}};
    meios::source_stack sources;
    meios::include_options includes;
    includes.unnamed_document_directory = held.root() / "doc";
    includes.outside_links              = links;
    meios::eval_scope scope;
    const include_tree::expansion_result out =
            meios::expand(include_tree::reads_leaf(spelled(row, ".xacro")), scope, sources, {}, meios::expansion_limits{}, meios::eval_policy::fail, {}, log, includes, {});
    return judged(out, include_tree::renders_link(out, named(row)));
}

verdict yaml_unnamed(const include_tree::tree &held, meios::link_policy links, const beside_row &row)
{
    meios::log_sink silent;
    meios::capturing_log_sink log{silent};
    meios::source_stack sources;
    const std::vector<std::filesystem::path> roots;
    meios::include_options includes;
    includes.unnamed_document_directory      = held.root() / "doc";
    includes.outside_links                   = links;
    const meios::text_resource_loader loader = meios::detail::make_yaml_text_loader(sources, roots, log, meios::default_byte_ceiling, includes);
    const meios::text_resource_result text   = loader(spelled(row, ".yaml"), {});
    if(text)
        return {*text == "name: " + named(row) + "\n", std::nullopt};
    return {false, log.first() ? std::optional{log.first()->code} : std::nullopt};
}

}

TEST_CASE("an include spelled beside its document through a link is followed only as far as the link level allows", "[xacro][include][link]")
{
    const include_tree::tree held;
    if(!beside_tree(held))
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }
    require_rows([&held](meios::link_policy links, const beside_row &row) { return include_named(held, links, row); }, meios::diagnostic_code::uncontained_asset);
}

TEST_CASE("a mesh or an auxiliary document spelled beside its document through a link is followed only as far as the link level allows", "[urdf][load][mesh][yaml][link]")
{
    const include_tree::tree held;
    if(!beside_tree(held))
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }
    require_rows(
            [&held](meios::link_policy links, const beside_row &row)
            {
                const beside_root_fixture::load_outcome out = load_at(beside_root_fixture::mesh_document(held, spelled(row, ".stl")), links);
                return judged(out, beside_root_fixture::resolves_to(out, held.root() / (std::string(row.plain) + ".stl")));
            },
            meios::diagnostic_code::uncontained_asset);
#ifdef MEIOS_HAS_YAML
    require_rows(
            [&held](meios::link_policy links, const beside_row &row)
            {
                const beside_root_fixture::load_outcome out = load_at(beside_root_fixture::yaml_document(held, "doc/robot.xacro", spelled(row, ".yaml")), links);
                return judged(out, beside_root_fixture::loads_link(out, named(row)));
            },
            meios::diagnostic_code::unresolved_asset);
#endif
}

TEST_CASE("an include or an auxiliary document read by a document under no name through a link beside its directory is followed only as far as the link level allows",
          "[xacro][include][yaml][unnamed][link]")
{
    const include_tree::tree held;
    if(!beside_tree(held))
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }
    const reader include = [&held](meios::link_policy links, const beside_row &row) { return include_unnamed(held, links, row); };
    const reader yaml    = [&held](meios::link_policy links, const beside_row &row) { return yaml_unnamed(held, links, row); };
    for(const reader &read : {include, yaml})
    {
        require_row(read, descending_rows[0], true, meios::diagnostic_code::uncontained_asset);
        require_row(read, climbing_rows[0], !include_tree::reduces_parent_lexically, meios::diagnostic_code::uncontained_asset);
    }
}
