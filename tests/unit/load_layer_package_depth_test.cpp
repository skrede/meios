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
#include <filesystem>
#include <system_error>

namespace
{

using include_tree::expansion_result;

expansion_result expand_under(const std::filesystem::path &document, const std::filesystem::path &layer)
{
    meios::log_sink_f log{[](auto &&...) {}};
    meios::source_stack sources;
    sources.push_back(meios::source_handle(meios::directory_source{layer, log}));
    meios::eval_scope scope;
    return meios::expand(include_tree::read_file(document), scope, sources, document, meios::expansion_limits{}, meios::eval_policy::fail, {}, log, meios::include_options{});
}

std::filesystem::path deep_workspace(const include_tree::tree &held)
{
    held.write("ws/p/urdf/c.xacro", include_tree::binds("p_urdf_c"));
    held.write("ws/sub/deep.xacro", include_tree::binds("deep"));
    held.write("outside.xacro", include_tree::binds("outside"));
    return held.root() / "ws";
}

std::filesystem::path reading(const include_tree::tree &held, const std::string &filename)
{
    return held.write("doc/top.xacro", include_tree::reads_leaf(filename));
}

bool linked_directory(const std::filesystem::path &target, const std::filesystem::path &link)
{
    std::error_code error;
    std::filesystem::create_directory_symlink(target, link, error);
    return !error;
}

#ifdef MEIOS_HAS_YAML
std::string loaded_name(const include_tree::tree &held, const std::filesystem::path &layer, const std::string &spec)
{
    meios::log_sink silent;
    meios::capturing_log_sink log{silent};
    meios::source_stack sources;
    sources.push_back(meios::source_handle(meios::directory_source{layer, log}));
    const std::string body = "<link name=\"${xacro.load_yaml('" + spec + "')['name']}\"/>";
    const auto loaded      = meios::load(held.write("doc/auxiliary.xacro", include_tree::robot(body)), meios::load_options{}, sources, log);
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

TEST_CASE("a file in a subdirectory of a directory layer's root reads, absolute or by a find's climb, and one above the root refuses as uncontained", "[xacro][include][layer]")
{
    const include_tree::tree held;
    const std::filesystem::path ws = deep_workspace(held);

    CHECK(include_tree::renders_link(expand_under(reading(held, (ws / "sub" / "deep.xacro").generic_string()), ws), "deep"));
    CHECK(include_tree::renders_link(expand_under(reading(held, "$(find p)/../sub/deep.xacro"), ws), "deep"));
    require_refused(expand_under(reading(held, (held.root() / "outside.xacro").generic_string()), ws), meios::diagnostic_code::uncontained_asset);
    require_refused(expand_under(reading(held, "$(find p)/../../outside.xacro"), ws), meios::diagnostic_code::uncontained_asset);
}

TEST_CASE("a link in a subdirectory of a directory layer's root out of it refuses, and a missing directory before a parent step there refuses on POSIX", "[xacro][include][layer]")
{
    const include_tree::tree held;
    const std::filesystem::path ws = deep_workspace(held);
    const expansion_result folded  = expand_under(reading(held, (ws / "sub" / "nonexist" / ".." / "deep.xacro").generic_string()), ws);
    if constexpr(include_tree::reduces_parent_lexically)
        CHECK(include_tree::renders_link(folded, "deep"));
    else
        require_refused(folded, meios::diagnostic_code::unresolved_include);
    if(!include_tree::linked(held.write("elsewhere/z.xacro", include_tree::binds("elsewhere")), ws / "sub" / "linked.xacro"))
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }
    require_refused(expand_under(reading(held, (ws / "sub" / "linked.xacro").generic_string()), ws), meios::diagnostic_code::uncontained_asset);
}

TEST_CASE("a directory layer's root given as a link admits a file in a subdirectory of its target by either spelling", "[xacro][include][link][layer]")
{
    const include_tree::tree held;
    const std::filesystem::path ws   = deep_workspace(held);
    const std::filesystem::path link = held.root() / "wslink";
    if(!linked_directory(ws, link))
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }
    CHECK(include_tree::renders_link(expand_under(reading(held, (ws / "sub" / "deep.xacro").generic_string()), link), "deep"));
    CHECK(include_tree::renders_link(expand_under(reading(held, (link / "sub" / "deep.xacro").generic_string()), link), "deep"));
}

#ifdef MEIOS_HAS_YAML
TEST_CASE("an absolute auxiliary document in a subdirectory of a directory layer's root loads with no package root", "[urdf][load][yaml][layer]")
{
    const include_tree::tree held;
    const std::filesystem::path ws = deep_workspace(held);
    held.write("ws/sub/v.yaml", "name: deep_v\n");
    held.write("v.yaml", "name: above_v\n");
    CHECK(loaded_name(held, ws, (ws / "sub" / "v.yaml").generic_string()) == "deep_v");
    CHECK(loaded_name(held, ws, (held.root() / "v.yaml").generic_string()).empty());
}
#endif
