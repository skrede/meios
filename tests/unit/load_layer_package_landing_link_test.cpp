#include "xacro_include_tree.h"

#include <meios/xacro.h>

#include <meios/io/source_stack.h>
#include <meios/io/directory_source.h>

#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/diagnostic_code.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string_view>
#include <system_error>

namespace
{

using include_tree::expansion_result;

enum class admitting
{
    document,
    layer,
    root
};

constexpr std::string_view kind_names[] = {"the document's directory", "a directory layer", "a package root"};

expansion_result expand_as(const std::filesystem::path &document, admitting kind, const std::filesystem::path &ws, bool follow)
{
    meios::log_sink_f log{[](auto &&...) {}};
    meios::source_stack sources;
    if(kind == admitting::layer)
        sources.push_back(meios::source_handle(meios::directory_source{ws, log}));
    std::vector<std::filesystem::path> roots;
    if(kind == admitting::root)
        roots.push_back(ws);
    meios::include_options includes;
    includes.follow_outside_links = follow;
    meios::eval_scope scope;
    return meios::expand(include_tree::read_file(document), scope, sources, document, meios::expansion_limits{}, meios::eval_policy::fail, {}, log, includes, roots);
}

// Where the platform takes a parent step lexically the landing names a file that is absent or outside, so only the refusal is asserted there.
bool refused(const expansion_result &out)
{
    if(out.has_value())
        return false;
    UNSCOPED_INFO(static_cast<std::int32_t>(out.error().code) << ": " << out.error().message);
    return include_tree::reduces_parent_lexically || out.error().code == meios::diagnostic_code::uncontained_asset;
}

bool directory_link(const std::filesystem::path &target, const std::filesystem::path &link)
{
    std::error_code error;
    std::filesystem::create_directories(target, error);
    std::filesystem::create_directories(link.parent_path(), error);
    std::filesystem::create_directory_symlink(target, link, error);
    return !error;
}

bool beside_tree(const include_tree::tree &held)
{
    held.write("b/ws/secret.xacro", include_tree::binds("secret"));
    std::filesystem::create_directories(held.root() / "a" / "ws");
    return directory_link(held.root() / "b" / "c", held.root() / "a" / "link");
}

bool bounded_tree(const include_tree::tree &held)
{
    const std::filesystem::path top = held.root();
    held.write("b/c/near.xacro", include_tree::binds("near"));
    held.write("outside.xacro", include_tree::binds("outside"));
    held.write("e/f/far.xacro", include_tree::binds("far"));
    held.write("b/c/h/close.xacro", include_tree::binds("close"));
    std::filesystem::create_directories(top / "a" / "ws");
    return directory_link(top / "b" / "c" / "d", top / "a" / "ws" / "l") && directory_link(top / "b" / "c" / "d", top / "a" / "doc" / "l") &&
            directory_link(top / "e" / "f" / "g", top / "b" / "c" / "l2") && directory_link(top / "b" / "c" / "h" / "i", top / "b" / "c" / "l3");
}

struct bounded_row
{
    std::string_view spelling;
    std::string_view binds;
};

constexpr bounded_row bounded_rows[] = {
        {"l/../near.xacro", "near"},
        {"l/../../../outside.xacro", ""},
        {"l/../l2/../far.xacro", ""},
        {"l/../l3/../close.xacro", "close"},
};

void require_bounded(const include_tree::tree &held, admitting kind, const bounded_row &row)
{
    const std::filesystem::path dir = held.root() / "a" / (kind == admitting::document ? "doc" : "ws");
    const std::string spelling      = dir.generic_string() + "/" + std::string(row.spelling);
    INFO(kind_names[static_cast<std::size_t>(kind)] << ": " << spelling);
    const std::filesystem::path top = held.write("a/doc/top.xacro", include_tree::reads_leaf(spelling));
    const std::filesystem::path ws  = held.root() / "a" / "ws";
    CHECK(refused(expand_as(top, kind, ws, false)));
    if(include_tree::reduces_parent_lexically || row.binds.empty())
        CHECK(refused(expand_as(top, kind, ws, true)));
    else
        CHECK(include_tree::renders_link(expand_as(top, kind, ws, true), row.binds));
}

}

TEST_CASE("an include spelled through a link's parent step outside every admitting directory refuses where the platform walks the step, even when outside links are followed",
          "[xacro][include][layer][link]")
{
    const include_tree::tree held;
    if(!beside_tree(held))
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }
    const std::string spelling      = (held.root() / "a" / "link").generic_string() + "/../ws/secret.xacro";
    const std::filesystem::path top = held.write("doc/top.xacro", include_tree::reads_leaf(spelling));
    for(const admitting kind : {admitting::layer, admitting::root})
        for(const bool follow : {false, true})
        {
            INFO(kind_names[static_cast<std::size_t>(kind)] << ", outside links followed: " << follow);
            CHECK(refused(expand_as(top, kind, held.root() / "a" / "ws", follow)));
        }
}

TEST_CASE("an include climbing out of a link inside an admitting directory is followed only to a landing beneath the parent of the link's target, even when "
          "outside links are followed",
          "[xacro][include][layer][link]")
{
    const include_tree::tree held;
    if(!bounded_tree(held))
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }
    for(const admitting kind : {admitting::document, admitting::layer, admitting::root})
        for(const bounded_row &row : bounded_rows)
            require_bounded(held, kind, row);
}
