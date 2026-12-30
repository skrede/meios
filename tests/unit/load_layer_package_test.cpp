#include "xacro_include_tree.h"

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
#include <filesystem>
#include <string_view>

namespace
{

using include_tree::expansion_result;

using paths = std::vector<std::filesystem::path>;

expansion_result expand_under(const std::filesystem::path &document, const std::filesystem::path &layer, const paths &package_roots = {})
{
    meios::log_sink_f log{ [](auto &&...) {} };
    meios::source_stack sources;
    sources.push_back(meios::source_handle(meios::directory_source{ layer, log }));
    meios::eval_scope scope;
    return meios::expand(include_tree::read_file(document), scope, sources, document, meios::expansion_limits{}, meios::eval_policy::fail, {}, log,
                         meios::include_options{}, package_roots);
}

std::filesystem::path workspace(const include_tree::tree &held)
{
    held.write("ws/p/urdf/c.xacro", include_tree::binds("p_urdf_c"));
    held.write("ws/q/a.xacro", include_tree::binds("q_a"));
    held.write("ws/loose.xacro", include_tree::binds("loose"));
    return held.root() / "ws";
}

std::filesystem::path reading(const include_tree::tree &held, const std::string &filename)
{
    return held.write("doc/top.xacro", include_tree::reads_leaf(filename));
}

std::filesystem::path reading_held(const include_tree::tree &held, const std::string &rest)
{
    const std::string body = "<xacro:property name=\"d\" value=\"$(find p)\"/>" + include_tree::include("${d}/" + rest) + "<link name=\"${leaf}\"/>";
    return held.write("doc/top.xacro", include_tree::robot(body));
}

#ifdef MEIOS_HAS_YAML
std::string loaded_link(const include_tree::tree &held, const std::filesystem::path &layer, const std::string &spec)
{
    meios::log_sink silent;
    meios::capturing_log_sink log{ silent };
    meios::source_stack sources;
    sources.push_back(meios::source_handle(meios::directory_source{ layer, log }));
    const std::string body = "<link name=\"${xacro.load_yaml('" + spec + "')['name']}\"/>";
    const auto loaded = meios::load_urdf(held.write("doc/auxiliary.xacro", include_tree::robot(body)), meios::urdf_load_options{}, sources, log);
    return loaded && loaded->robot.links.size() == 1 ? loaded->robot.links.front().name : std::string{};
}
#endif

void require_refused(const expansion_result &out, meios::diagnostic_code code)
{
    REQUIRE_FALSE(out.has_value());
    INFO(out.error().message);
    CHECK(out.error().code == code);
}

}

TEST_CASE("a held find through a directory layer with no package root reads the file it lands on in the package", "[xacro][include][find][layer]")
{
    const include_tree::tree held;
    const std::filesystem::path ws = workspace(held);

    CHECK(include_tree::renders_link(expand_under(reading_held(held, "urdf/c.xacro"), ws), "p_urdf_c"));
    CHECK(include_tree::renders_link(expand_under(reading(held, (ws / "p" / "urdf" / "c.xacro").generic_string()), ws), "p_urdf_c"));
}

TEST_CASE("a find climb through a directory layer with no package root reads a sibling package's file", "[xacro][include][find][layer]")
{
    const include_tree::tree held;
    const std::filesystem::path ws = workspace(held);

    CHECK(include_tree::renders_link(expand_under(reading(held, "$(find p)/../q/a.xacro"), ws), "q_a"));
    CHECK(include_tree::renders_link(expand_under(reading_held(held, "../q/a.xacro"), ws), "q_a"));
}

TEST_CASE("a find-led link into a sibling package of a directory layer reads with or without the layer as a package root", "[xacro][include][find][layer]")
{
    const include_tree::tree held;
    const std::filesystem::path ws = workspace(held);
    if(!include_tree::linked(ws / "q" / "a.xacro", ws / "p" / "urdf" / "a.xacro"))
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }
    CHECK(include_tree::renders_link(expand_under(reading(held, "$(find p)/urdf/a.xacro"), ws), "q_a"));
    CHECK(include_tree::renders_link(expand_under(reading(held, "$(find p)/urdf/a.xacro"), ws, { ws }), "q_a"));
}

TEST_CASE("a landing directly in a directory layer's root reads and one in a directory outside it or above it refuses as uncontained", "[xacro][include][layer]")
{
    const include_tree::tree held;
    const std::filesystem::path ws        = workspace(held);
    const std::filesystem::path elsewhere = held.write("elsewhere/z.xacro", include_tree::binds("elsewhere"));
    held.write("outside.xacro", include_tree::binds("outside"));

    CHECK(include_tree::renders_link(expand_under(reading(held, (ws / "loose.xacro").generic_string()), ws), "loose"));
    CHECK(include_tree::renders_link(expand_under(reading(held, "$(find p)/../loose.xacro"), ws), "loose"));
    require_refused(expand_under(reading(held, elsewhere.generic_string()), ws), meios::diagnostic_code::uncontained_asset);
    require_refused(expand_under(reading(held, "$(find p)/../../outside.xacro"), ws), meios::diagnostic_code::uncontained_asset);
}

TEST_CASE("a link directly in a directory layer's root out of it refuses", "[xacro][include][layer]")
{
    const include_tree::tree held;
    const std::filesystem::path ws = workspace(held);
    if(!include_tree::linked(held.write("elsewhere/z.xacro", include_tree::binds("elsewhere")), ws / "loose_link.xacro"))
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }
    require_refused(expand_under(reading(held, (ws / "loose_link.xacro").generic_string()), ws), meios::diagnostic_code::uncontained_asset);
}

#ifdef MEIOS_HAS_YAML
TEST_CASE("an auxiliary document a find names through a directory layer with no package root loads", "[urdf][load][yaml][layer]")
{
    const include_tree::tree held;
    const std::filesystem::path ws = workspace(held);
    held.write("ws/p/config/v.yaml", "name: y_v\n");

    CHECK(loaded_link(held, ws, "$(find p)/config/v.yaml") == "y_v");
}

TEST_CASE("an absolute auxiliary document directly in a directory layer's root loads with no package root", "[urdf][load][yaml][layer]")
{
    const include_tree::tree held;
    const std::filesystem::path ws = workspace(held);
    held.write("ws/loose.yaml", "name: loose_v\n");
    held.write("elsewhere/v.yaml", "name: elsewhere_v\n");
    CHECK(loaded_link(held, ws, (ws / "loose.yaml").generic_string()) == "loose_v");
    CHECK(loaded_link(held, ws, (held.root() / "elsewhere" / "v.yaml").generic_string()).empty());
}
#endif
