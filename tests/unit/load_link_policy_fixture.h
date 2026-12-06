#ifndef HPP_GUARD_MEIOS_UNIT_LOAD_LINK_POLICY_FIXTURE_H
#define HPP_GUARD_MEIOS_UNIT_LOAD_LINK_POLICY_FIXTURE_H

#include "xacro_include_tree.h"
#include "load_beside_root_fixture.h"
#include "load_layer_followed_fixture.h"

#include <meios/urdf.h>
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

namespace link_policy_fixture
{

using layer_followed::admitting;

inline constexpr std::string_view level_names[] = {"contained", "follow", "any"};

inline constexpr meios::link_policy levels[] = {meios::link_policy::contained, meios::link_policy::follow, meios::link_policy::any};

// `ws/l` names `ws` itself, `ws/up` the tree's root above `ws`, `ws/out` a directory beside both, and `m` names `q/sub`.
inline bool link_tree(const include_tree::tree &held)
{
    const std::filesystem::path top = held.root();
    held.write("secret.xacro", include_tree::binds("secret"));
    held.write("far/d/x.xacro", include_tree::binds("x"));
    held.write("far/sib.xacro", include_tree::binds("sib"));
    held.write("q/sub/passed.xacro", include_tree::binds("passed"));
    std::filesystem::create_directories(top / "ws");
    return layer_followed::directory_link(top / "ws", top / "ws" / "l") && layer_followed::directory_link(top, top / "ws" / "up") &&
            layer_followed::directory_link(top / "far" / "d", top / "ws" / "out") && layer_followed::directory_link(top / "q" / "sub", top / "m");
}

inline void write_readers(const include_tree::tree &held, const std::string &stem)
{
    const std::string name = std::filesystem::path(stem).filename().string();
    held.write(stem + ".xacro", include_tree::binds(name));
    held.write(stem + ".stl", "solid " + name + "\nendsolid " + name + "\n");
    held.write(stem + ".yaml", "name: " + name + "\n");
}

// The same three links made beside `doc`, `m` naming `q/sub`, and `l2` and `far/l2` naming `e/f`, over an include, a mesh and an
// auxiliary document at each plain place.
inline bool beside_tree(const include_tree::tree &held)
{
    const std::filesystem::path top = held.root();
    for(const std::string stem : {"secret", "far/d/x", "far/sib", "q/sub/passed", "e/far"})
        write_readers(held, stem);
    std::filesystem::create_directories(top / "doc");
    return layer_followed::directory_link(top / "doc", top / "doc" / "l") && layer_followed::directory_link(top, top / "doc" / "up") &&
            layer_followed::directory_link(top / "far" / "d", top / "doc" / "out") && layer_followed::directory_link(top / "q" / "sub", top / "m") &&
            layer_followed::directory_link(top / "e" / "f", top / "l2") && layer_followed::directory_link(top / "e" / "f", top / "far" / "l2");
}

inline beside_root_fixture::load_outcome load_at(const std::filesystem::path &document, meios::link_policy links)
{
    meios::load_options options;
    options.includes.outside_links = links;
    return layer_followed::shown(meios::load(document, options));
}

// Both `a/doc` and `a/ws` hold `l` naming the directory itself, `up` naming `a` and `out` naming `home/robot`, beside `home/dotssh`;
// `a/m` names `a/q/sub`.
inline bool matrix_tree(const include_tree::tree &held)
{
    const std::filesystem::path top = held.root();
    for(const std::string stem : {"a/secret", "home/robot/x", "home/dotssh/secret", "a/q/sub/passed"})
        write_readers(held, stem);
    bool made = layer_followed::directory_link(top / "a" / "q" / "sub", top / "a" / "m");
    for(const std::filesystem::path &dir : {top / "a" / "doc", top / "a" / "ws"})
        made = made && layer_followed::directory_link(dir, dir / "l") && layer_followed::directory_link(top / "a", dir / "up") &&
                layer_followed::directory_link(top / "home" / "robot", dir / "out");
    return made;
}

inline std::filesystem::path matrix_directory(const include_tree::tree &held, admitting kind)
{
    return held.root() / "a" / (kind == admitting::document ? "doc" : "ws");
}

struct matrix_row
{
    bool followed;
    std::string_view plain;
    std::string_view spelling;
    bool climbs;
};

inline constexpr matrix_row matrix_rows[] = {
        {false, "a/secret", "l/../secret", true},
        {false, "a/secret", "up/secret", false},
        {true, "home/robot/x", "out/x", false},
        {true, "home/robot/x", "out/../robot/x", true},
        {false, "home/dotssh/secret", "out/../dotssh/secret", true},
        {false, "a/q/sub/passed", "up/m/../sub/passed", true},
};

inline std::string matrix_spelling(const include_tree::tree &held, admitting kind, const matrix_row &row)
{
    return matrix_directory(held, kind).generic_string() + "/" + std::string(row.spelling);
}

inline std::string stem_of(const matrix_row &row)
{
    return std::filesystem::path(row.plain).filename().string();
}

inline bool walked_here(const matrix_row &row)
{
    return !row.climbs || !include_tree::reduces_parent_lexically;
}

inline beside_root_fixture::load_outcome load_at(const std::filesystem::path &document, admitting kind, const std::filesystem::path &dir, meios::link_policy links)
{
    if(kind == admitting::layer)
        return layer_followed::shown(layer_followed::load_with(document, dir, layer_followed::following(links)));
    meios::log_sink silent;
    meios::capturing_log_sink log{silent};
    meios::source_stack sources;
    meios::load_options options;
    if(kind == admitting::root)
        options.package_roots = {dir};
    options.includes.outside_links = links;
    return layer_followed::shown(meios::load(document, options, sources, log));
}

inline include_tree::expansion_result expand_at(const std::filesystem::path &document, admitting kind, const std::filesystem::path &dir, meios::link_policy links)
{
    if(kind == admitting::layer)
        return layer_followed::expand_following(document, dir, links);
    meios::source_stack sources;
    const std::vector<std::filesystem::path> roots = kind == admitting::root ? std::vector{dir} : std::vector<std::filesystem::path>{};
    return layer_followed::expand_with(document, sources, links, roots);
}

struct level_verdict
{
    bool read;
    std::optional<meios::diagnostic_code> refused;
};

using matrix_reader = std::function<level_verdict(meios::link_policy, const std::string &)>;

template<typename Outcome>
level_verdict verdict_of(const Outcome &out, bool read)
{
    if(!out)
        UNSCOPED_INFO(out.error().message);
    return {read, out ? std::nullopt : std::optional{out.error().code}};
}

// Where the platform reduces a parent step lexically the landing names an absent file, so only the refusal is asserted there.
inline void require_matrix_row(const matrix_reader &read, std::string_view label, const std::string &spelling, bool followed, bool walked, meios::diagnostic_code code)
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
        else if(links == meios::link_policy::any || (links == meios::link_policy::follow && followed))
            CHECK(got.read);
        else
            CHECK(got.refused == code);
    }
}

}

#endif
