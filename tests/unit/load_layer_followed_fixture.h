#ifndef HPP_GUARD_MEIOS_UNIT_LOAD_LAYER_FOLLOWED_FIXTURE_H
#define HPP_GUARD_MEIOS_UNIT_LOAD_LAYER_FOLLOWED_FIXTURE_H

#include "xacro_include_tree.h"
#include "load_beside_root_fixture.h"

#include <meios/urdf.h>
#include <meios/xacro.h>

#include <meios/io/source_stack.h>
#include <meios/io/directory_source.h>

#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/diagnostic_code.h>
#include <meios/diagnostic/capturing_log_sink.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstdint>
#include <filesystem>
#include <string_view>
#include <system_error>

namespace layer_followed
{

using include_tree::expansion_result;
using beside_root_fixture::load_outcome;

enum class admitting
{
    document,
    layer,
    root
};

inline constexpr std::string_view kind_names[] = {"the document's directory", "a directory layer", "a package root"};

inline expansion_result expand_with(const std::filesystem::path &document, meios::source_stack &sources, meios::link_policy links, const std::vector<std::filesystem::path> &roots)
{
    meios::log_sink_f log{[](auto &&...) {}};
    meios::include_options includes;
    includes.outside_links = links;
    meios::eval_scope scope;
    return meios::expand(include_tree::read_file(document), scope, sources, document, meios::expansion_limits{}, meios::eval_policy::fail, {}, log, includes, roots);
}

inline expansion_result expand_following(const std::filesystem::path &document, const std::filesystem::path &layer, meios::link_policy links)
{
    meios::log_sink_f log{[](auto &&...) {}};
    meios::source_stack sources;
    sources.push_back(meios::source_handle(meios::directory_source{layer, log}));
    return expand_with(document, sources, links, {});
}

inline expansion_result expand_rooted(const std::filesystem::path &document, const std::filesystem::path &root, meios::link_policy links)
{
    meios::source_stack sources;
    return expand_with(document, sources, links, {root});
}

inline std::filesystem::path reading(const include_tree::tree &held, const std::string &filename)
{
    return held.write("doc/top.xacro", include_tree::reads_leaf(filename));
}

inline bool link_elsewhere(const include_tree::tree &held, const std::filesystem::path &link)
{
    return include_tree::linked(held.root() / "elsewhere" / "z.xacro", link);
}

inline void require_refused(const expansion_result &out, meios::diagnostic_code code)
{
    REQUIRE_FALSE(out.has_value());
    INFO(out.error().message);
    CHECK(out.error().code == code);
}

inline bool alias_directory(const std::filesystem::path &target, const std::filesystem::path &link)
{
    std::error_code error;
    std::filesystem::create_directories(link.parent_path(), error);
    std::filesystem::create_directory_symlink(target, link, error);
    return !error;
}

inline bool directory_link(const std::filesystem::path &target, const std::filesystem::path &link)
{
    std::error_code error;
    std::filesystem::create_directories(target, error);
    std::filesystem::create_directories(link.parent_path(), error);
    std::filesystem::create_directory_symlink(target, link, error);
    return !error;
}

// The root names `<t>/b/ws` where the platform walks the parent step at the link's target, and `<t>/a/ws` where it reduces the step.
inline std::filesystem::path include_through_parent_step(const include_tree::tree &held)
{
    held.write("b/ws/p/urdf/c.xacro", include_tree::binds("p_urdf_c"));
    held.write("a/ws/secret.xacro", include_tree::binds("secret"));
    held.write("elsewhere/z.xacro", include_tree::binds("elsewhere"));
    std::filesystem::create_directories(held.root() / "b" / "c");
    if(!alias_directory(held.root() / "b" / "c", held.root() / "a" / "link") || !link_elsewhere(held, held.root() / "b" / "ws" / "linked.xacro"))
        return {};
    return held.root() / "a" / "link" / ".." / "ws";
}

inline void require_followed_only_when_asked(const std::filesystem::path &top, const std::filesystem::path &ws)
{
    require_refused(expand_following(top, ws, meios::link_policy::contained), meios::diagnostic_code::uncontained_asset);
    CHECK(include_tree::renders_link(expand_following(top, ws, meios::link_policy::any), "elsewhere"));
}

inline load_outcome load_with(const std::filesystem::path &document, const std::filesystem::path &layer, const meios::include_options &includes)
{
    meios::log_sink silent;
    meios::capturing_log_sink log{silent};
    meios::source_stack sources{meios::directory_source{layer, log}};
    meios::load_options options;
    options.includes = includes;
    return meios::load(document, options, sources, log);
}

inline meios::include_options following(meios::link_policy links)
{
    meios::include_options includes;
    includes.outside_links = links;
    return includes;
}

inline const load_outcome &shown(const load_outcome &loaded)
{
    if(!loaded)
        UNSCOPED_INFO(static_cast<std::int32_t>(loaded.error().code) << ": " << loaded.error().message);
    return loaded;
}

inline bool refuses(const load_outcome &loaded, meios::diagnostic_code code)
{
    return !shown(loaded) && loaded.error().code == code;
}

inline std::filesystem::path readers_through_parent_step(const include_tree::tree &held)
{
    held.write("b/ws/p/urdf/c.xacro", include_tree::binds("p_urdf_c"));
    held.write("a/ws/secret.stl", "solid s\nendsolid s\n");
    held.write("a/ws/secret.yaml", "name: secret\n");
    const std::filesystem::path mesh = held.write("elsewhere/z.stl", "solid z\nendsolid z\n");
    const std::filesystem::path yaml = held.write("elsewhere/z.yaml", "name: elsewhere\n");
    const std::filesystem::path ws   = held.root() / "b" / "ws";
    if(!directory_link(held.root() / "b" / "c", held.root() / "a" / "link") || !include_tree::linked(mesh, ws / "linked.stl") || !include_tree::linked(yaml, ws / "linked.yaml"))
        return {};
    return held.root() / "a" / "link" / ".." / "ws";
}

}

#endif
