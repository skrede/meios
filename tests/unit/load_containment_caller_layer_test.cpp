#include "xacro_include_tree.h"

#include <meios/xacro.h>

#include <meios/io/source_stack.h>
#include <meios/io/package_source.h>
#include <meios/io/resolved_asset.h>

#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/diagnostic_code.h>

#include <catch2/catch_test_macros.hpp>

#include <optional>
#include <filesystem>
#include <string_view>

namespace
{

// Answers the one package `pp` from a plain directory and states no directory, as a caller's own source may.
class caller_layer
{
public:
    explicit caller_layer(const std::filesystem::path &directory)
            : m_directory(directory)
    {
    }

    static meios::capability_descriptor capabilities()
    {
        return {meios::source_kind::directory, false};
    }

    std::optional<meios::resolved_asset> locate(std::string_view package, std::string_view relative) const
    {
        const std::optional<std::filesystem::path> path = path_of(package, relative);
        if(!path || !std::filesystem::exists(*path))
            return std::nullopt;
        return meios::resolved_asset(*path);
    }

    std::optional<std::filesystem::path> path_of(std::string_view package, std::string_view relative) const
    {
        if(package != "pp")
            return std::nullopt;
        return m_directory / relative;
    }

    bool answers(std::string_view package, std::string_view relative) const
    {
        return locate(package, relative).has_value();
    }

private:
    std::filesystem::path m_directory;
};

include_tree::expansion_result expand_through_caller(const include_tree::tree &held, std::string_view filename)
{
    const std::filesystem::path document = held.write("doc/top.xacro", include_tree::reads_leaf(filename));
    meios::log_sink silent;
    meios::source_stack sources{caller_layer{held.root() / "pp"}};
    return include_tree::expand_file(document, sources, silent);
}

}

TEST_CASE("a find a caller's own layer serves admits the directory it located for the include it leads", "[urdf][xacro][include][containment][find]")
{
    const include_tree::tree held;
    held.write("pp/urdf/c.xacro", include_tree::binds("caller_find"));

    REQUIRE(include_tree::renders_link(expand_through_caller(held, "$(find pp)/urdf/c.xacro"), "caller_find"));
}

TEST_CASE("a file linked out of the directory a caller's own layer's find located refuses as uncontained", "[urdf][xacro][include][containment][find][link]")
{
    const include_tree::tree held;
    const std::filesystem::path target = held.write("outside/x.xacro", include_tree::binds("outside"));
    std::filesystem::create_directories(held.root() / "pp" / "urdf");
    if(!include_tree::linked(target, held.root() / "pp" / "urdf" / "linked.xacro"))
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }

    const include_tree::expansion_result out = expand_through_caller(held, "$(find pp)/urdf/linked.xacro");
    REQUIRE_FALSE(out.has_value());
    REQUIRE(out.error().code == meios::diagnostic_code::uncontained_asset);
}
