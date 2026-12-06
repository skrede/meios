#include "xacro_include_tree.h"
#include "load_beside_root_fixture.h"
#include "load_layer_followed_fixture.h"

#include <meios/diagnostic/diagnostic_code.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <cstdint>
#include <filesystem>

using namespace layer_followed;

namespace parent_step
{

void walked_include(const include_tree::tree &held, const std::filesystem::path &root)
{
    const std::filesystem::path top = reading(held, (held.root() / "b" / "ws" / "linked.xacro").generic_string());
    require_followed_only_when_asked(top, root);
    require_refused(expand_rooted(top, root, meios::link_policy::contained), meios::diagnostic_code::uncontained_asset);
    CHECK(include_tree::renders_link(expand_rooted(top, root, meios::link_policy::any), "elsewhere"));
    require_followed_only_when_asked(reading(held, "$(find p)/../linked.xacro"), root);
}

void reduced_include(const include_tree::tree &held, const std::filesystem::path &root)
{
    const std::filesystem::path top = reading(held, (held.root() / "b" / "ws" / "linked.xacro").generic_string());
    for(const meios::link_policy links : {meios::link_policy::contained, meios::link_policy::follow, meios::link_policy::any})
    {
        INFO("link level: " << static_cast<std::int32_t>(links));
        require_refused(expand_following(top, root, links), meios::diagnostic_code::uncontained_asset);
        require_refused(expand_rooted(top, root, links), meios::diagnostic_code::uncontained_asset);
    }
    CHECK_FALSE(expand_following(reading(held, "$(find p)/../linked.xacro"), root, meios::link_policy::any).has_value());
}

bool refused_either_way(const std::filesystem::path &document, const std::filesystem::path &root, meios::diagnostic_code code)
{
    const bool unset = refuses(load_with(document, root, following(meios::link_policy::contained)), code);
    const bool set   = refuses(load_with(document, root, following(meios::link_policy::any)), code);
    return unset && set;
}

void walked_readers(const include_tree::tree &held, const std::filesystem::path &root)
{
    const std::filesystem::path top = held.root();
    CHECK(refused_either_way(beside_root_fixture::mesh_document(held, (top / "a" / "ws" / "secret.stl").generic_string()), root, meios::diagnostic_code::uncontained_asset));
    const std::filesystem::path mesh = beside_root_fixture::mesh_document(held, (top / "b" / "ws" / "linked.stl").generic_string());
    CHECK(refuses(load_with(mesh, root, following(meios::link_policy::contained)), meios::diagnostic_code::uncontained_asset));
    CHECK(beside_root_fixture::resolves_to(shown(load_with(mesh, root, following(meios::link_policy::any))), top / "elsewhere" / "z.stl"));
    const std::filesystem::path found_mesh = beside_root_fixture::mesh_document(held, "$(find p)/../linked.stl");
    CHECK(refuses(load_with(found_mesh, root, following(meios::link_policy::contained)), meios::diagnostic_code::uncontained_asset));
    CHECK(beside_root_fixture::resolves_to(shown(load_with(found_mesh, root, following(meios::link_policy::any))), top / "elsewhere" / "z.stl"));
#ifdef MEIOS_HAS_YAML
    const std::filesystem::path plain = beside_root_fixture::yaml_document(held, "doc/robot.xacro", (top / "a" / "ws" / "secret.yaml").generic_string());
    CHECK(refused_either_way(plain, root, meios::diagnostic_code::unresolved_asset));
    const std::filesystem::path yaml = beside_root_fixture::yaml_document(held, "doc/robot.xacro", (top / "b" / "ws" / "linked.yaml").generic_string());
    CHECK(refuses(load_with(yaml, root, following(meios::link_policy::contained)), meios::diagnostic_code::unresolved_asset));
    CHECK(beside_root_fixture::loads_link(shown(load_with(yaml, root, following(meios::link_policy::any))), "elsewhere"));
    const std::filesystem::path found_yaml = beside_root_fixture::yaml_document(held, "doc/robot.xacro", "$(find p)/../linked.yaml");
    CHECK(refuses(load_with(found_yaml, root, following(meios::link_policy::contained)), meios::diagnostic_code::unresolved_asset));
    CHECK(beside_root_fixture::loads_link(shown(load_with(found_yaml, root, following(meios::link_policy::any))), "elsewhere"));
#endif
}

load_outcome mesh_loaded(const include_tree::tree &held, const std::string &filename, const std::filesystem::path &root, meios::link_policy links)
{
    return shown(load_with(beside_root_fixture::mesh_document(held, filename), root, following(links)));
}

#ifdef MEIOS_HAS_YAML
load_outcome yaml_loaded(const include_tree::tree &held, const std::string &spec, const std::filesystem::path &root, meios::link_policy links)
{
    return shown(load_with(beside_root_fixture::yaml_document(held, "doc/robot.xacro", spec), root, following(links)));
}
#endif

void reduced_readers(const include_tree::tree &held, const std::filesystem::path &root)
{
    const std::filesystem::path top = held.root();
    for(const meios::link_policy links : {meios::link_policy::contained, meios::link_policy::follow, meios::link_policy::any})
    {
        INFO("link level: " << static_cast<std::int32_t>(links));
        CHECK(beside_root_fixture::resolves_to(mesh_loaded(held, (top / "a" / "ws" / "secret.stl").generic_string(), root, links), top / "a" / "ws" / "secret.stl"));
        CHECK(refuses(mesh_loaded(held, (top / "b" / "ws" / "linked.stl").generic_string(), root, links), meios::diagnostic_code::uncontained_asset));
        CHECK_FALSE(mesh_loaded(held, "$(find p)/../linked.stl", root, links));
#ifdef MEIOS_HAS_YAML
        CHECK(beside_root_fixture::loads_link(yaml_loaded(held, (top / "a" / "ws" / "secret.yaml").generic_string(), root, links), "secret"));
        CHECK(refuses(yaml_loaded(held, (top / "b" / "ws" / "linked.yaml").generic_string(), root, links), meios::diagnostic_code::unresolved_asset));
        CHECK_FALSE(yaml_loaded(held, "$(find p)/../linked.yaml", root, links));
#endif
    }
}

}

TEST_CASE("a plain file under the lexical form of a directory layer or package root spelled through a link's parent step refuses on POSIX even when outside links are followed",
          "[xacro][include][layer][link]")
{
    const include_tree::tree held;
    const std::filesystem::path root = include_through_parent_step(held);
    if(root.empty())
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }
    const std::filesystem::path top = reading(held, (held.root() / "a" / "ws" / "secret.xacro").generic_string());
    for(const meios::link_policy links : {meios::link_policy::contained, meios::link_policy::follow, meios::link_policy::any})
    {
        INFO("link level: " << static_cast<std::int32_t>(links));
        if constexpr(include_tree::reduces_parent_lexically)
        {
            CHECK(include_tree::renders_link(expand_following(top, root, links), "secret"));
            CHECK(include_tree::renders_link(expand_rooted(top, root, links), "secret"));
        }
        else
        {
            require_refused(expand_following(top, root, links), meios::diagnostic_code::uncontained_asset);
            require_refused(expand_rooted(top, root, links), meios::diagnostic_code::uncontained_asset);
        }
    }
}

TEST_CASE("a link inside the target of a directory layer or package root spelled through a link's parent step is followed on POSIX only when outside links are followed",
          "[xacro][include][layer][link]")
{
    const include_tree::tree held;
    const std::filesystem::path root = include_through_parent_step(held);
    if(root.empty())
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }
    if constexpr(include_tree::reduces_parent_lexically)
        parent_step::reduced_include(held, root);
    else
        parent_step::walked_include(held, root);
}

TEST_CASE("a mesh or an auxiliary document under the lexical form of a directory layer root spelled through a link's parent step refuses on POSIX even when outside "
          "links are followed",
          "[urdf][load][mesh][yaml][layer][link]")
{
    const include_tree::tree held;
    const std::filesystem::path root = readers_through_parent_step(held);
    if(root.empty())
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }
    if constexpr(include_tree::reduces_parent_lexically)
        parent_step::reduced_readers(held, root);
    else
        parent_step::walked_readers(held, root);
}
