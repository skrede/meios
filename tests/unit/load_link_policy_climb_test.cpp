#include "xacro_include_tree.h"
#include "load_beside_root_fixture.h"
#include "load_link_policy_fixture.h"
#include "load_layer_followed_fixture.h"

#include <meios/io/source_stack.h>

#include <meios/diagnostic/diagnostic_code.h>

#include <catch2/catch_test_macros.hpp>

#include <span>
#include <string>
#include <vector>
#include <filesystem>
#include <string_view>

namespace
{

using namespace link_policy_fixture;

struct layer_reader
{
    std::string_view label;
    matrix_reader read;
    meios::diagnostic_code code;
};

// Each reader writes the document it loads, `doc/robot.xacro` or `doc/top.xacro`, into `held`.
layer_reader include_reader(const include_tree::tree &held, const std::filesystem::path &layer, const std::string &name)
{
    return {"include",
            [&held, layer, name](meios::link_policy links, const std::string &spelling)
            {
                const include_tree::expansion_result out = layer_followed::expand_following(layer_followed::reading(held, spelling + ".xacro"), layer, links);
                return verdict_of(out, include_tree::renders_link(out, name));
            },
            meios::diagnostic_code::uncontained_asset};
}

layer_reader mesh_reader(const include_tree::tree &held, const std::filesystem::path &layer, const std::filesystem::path &mesh)
{
    return {"mesh",
            [&held, layer, mesh](meios::link_policy links, const std::string &spelling)
            {
                const std::filesystem::path document        = beside_root_fixture::mesh_document(held, spelling + ".stl");
                const beside_root_fixture::load_outcome out = layer_followed::load_with(document, layer, layer_followed::following(links));
                return verdict_of(out, beside_root_fixture::resolves_to(out, mesh));
            },
            meios::diagnostic_code::uncontained_asset};
}

#ifdef MEIOS_HAS_YAML
layer_reader yaml_reader(const include_tree::tree &held, const std::filesystem::path &layer, const std::string &name)
{
    return {"auxiliary document",
            [&held, layer, name](meios::link_policy links, const std::string &spelling)
            {
                const std::filesystem::path document        = beside_root_fixture::yaml_document(held, "doc/robot.xacro", spelling + ".yaml");
                const beside_root_fixture::load_outcome out = layer_followed::load_with(document, layer, layer_followed::following(links));
                return verdict_of(out, beside_root_fixture::loads_link(out, name));
            },
            meios::diagnostic_code::unresolved_asset};
}
#endif

std::vector<layer_reader> layer_readers(const include_tree::tree &held, const std::filesystem::path &layer, const std::string &name, const std::filesystem::path &mesh)
{
    std::vector<layer_reader> readers{include_reader(held, layer, name), mesh_reader(held, layer, mesh)};
#ifdef MEIOS_HAS_YAML
    readers.push_back(yaml_reader(held, layer, name));
#endif
    return readers;
}

void require_climbs(const layer_reader &reader, const include_tree::tree &held)
{
    const bool walked = !include_tree::reduces_parent_lexically;
    require_matrix_row(reader.read, reader.label, "$(find p)/../linked", false, walked, reader.code);
    require_matrix_row(reader.read, reader.label, (held.root() / "b" / "ws" / "linked").generic_string(), true, walked, reader.code);
}

void require_root_bound()
{
    const include_tree::tree held;
    const std::filesystem::path ws = held.root() / "a" / "ws";
    write_readers(held, "a/secret");
    std::filesystem::create_directories(ws);
    if(!std::filesystem::is_directory("/usr") || !layer_followed::alias_directory("/usr", ws / "l") || !layer_followed::alias_directory("/", ws / "r"))
    {
        SUCCEED("this host has no /usr directory or cannot create a symlink");
        return;
    }
    const std::string within = std::filesystem::canonical(held.root() / "a").relative_path().generic_string() + "/secret";
    for(const layer_reader &reader : layer_readers(held, ws, "secret", held.root() / "a" / "secret.stl"))
        for(const std::string &spelling : {(ws / "l").generic_string() + "/../" + within, (ws / "r").generic_string() + "/" + within})
            require_matrix_row(reader.read, reader.label, spelling, false, true, reader.code);
}

}

TEST_CASE("a find-rendered climb under a root spelled through a link's parent step is followed only at the widest link level", "[urdf][load][xacro][mesh][yaml][layer][link]")
{
    const include_tree::tree included;
    const include_tree::tree read;
    const std::filesystem::path include_root = layer_followed::include_through_parent_step(included);
    const std::filesystem::path readers_root = layer_followed::readers_through_parent_step(read);
    if(include_root.empty() || readers_root.empty())
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }
    const std::vector<layer_reader> includes = layer_readers(included, include_root, "elsewhere", {});
    const std::vector<layer_reader> readers  = layer_readers(read, readers_root, "elsewhere", read.root() / "elsewhere" / "z.stl");
    require_climbs(includes.front(), included);
    for(const layer_reader &reader : std::span(readers).subspan(1))
        require_climbs(reader, read);
}

TEST_CASE("a link to a directory directly under the filesystem root, or to the root itself, is followed out of its target only at the widest link level",
          "[urdf][load][xacro][mesh][yaml][layer][link]")
{
    if constexpr(include_tree::reduces_parent_lexically)
        SUCCEED("this host reduces a parent step lexically");
    else
        require_root_bound();
}

TEST_CASE("a spelling back through a linked directory beside the document is followed only at the widest link level", "[xacro][include][link]")
{
    const include_tree::tree held;
    held.write("elsewhere/x.xacro", include_tree::binds("through_link"));
    if(!layer_followed::directory_link(held.root() / "elsewhere" / "d", held.root() / "doc" / "sub"))
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }
    require_matrix_row(
            [&held](meios::link_policy links, const std::string &spelling)
            {
                meios::source_stack sources;
                const include_tree::expansion_result out = layer_followed::expand_with(layer_followed::reading(held, spelling), sources, links, {});
                return verdict_of(out, include_tree::renders_link(out, "through_link"));
            },
            "include", "sub/../x.xacro", false, !include_tree::reduces_parent_lexically, meios::diagnostic_code::uncontained_asset);
}
