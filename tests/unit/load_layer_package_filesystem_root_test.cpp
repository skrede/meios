#include "xacro_include_tree.h"

#include <meios/urdf.h>
#include <meios/xacro.h>

#include <meios/io/source_stack.h>
#include <meios/io/package_source.h>
#include <meios/io/resolved_asset.h>

#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/diagnostic_code.h>
#include <meios/diagnostic/capturing_log_sink.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <cstdint>
#include <utility>
#include <variant>
#include <optional>
#include <filesystem>
#include <string_view>
#include <system_error>

namespace
{

using load_outcome = meios::expected<meios::load_result, meios::load_error>;

// A layer written outside the library, configured with a filesystem root: it answers only the empty package,
// whose path is that root, and its own lookup holds nothing.
class root_layer
{
public:
    explicit root_layer(std::filesystem::path root)
            : m_root(std::move(root))
    {
    }

    static meios::capability_descriptor capabilities()
    {
        return {meios::source_kind::directory, false};
    }

    std::optional<meios::resolved_asset> locate(std::string_view, std::string_view)
    {
        return std::nullopt;
    }

    std::optional<std::filesystem::path> path_of(std::string_view package, std::string_view relative) const
    {
        return answers(package, relative) ? std::optional<std::filesystem::path>{m_root} : std::nullopt;
    }

    bool answers(std::string_view package, std::string_view relative) const
    {
        return package.empty() && relative.empty();
    }

private:
    std::filesystem::path m_root;
};

include_tree::expansion_result expand_under_root(const include_tree::tree &held, const std::filesystem::path &included)
{
    meios::log_sink silent;
    meios::source_stack sources{root_layer{held.root().root_path()}};
    return include_tree::expand_file(held.write("doc/top.xacro", include_tree::reads_leaf(included.generic_string())), sources, silent);
}

load_outcome load_under_root(const include_tree::tree &held, const std::filesystem::path &mesh)
{
    meios::log_sink silent;
    meios::capturing_log_sink log{silent};
    meios::source_stack sources{root_layer{held.root().root_path()}};
    const std::string body = "<link name=\"base\"><visual><geometry><mesh filename=\"" + mesh.generic_string() + "\"/></geometry></visual></link>";
    return meios::load(held.write("doc/robot.xacro", include_tree::robot(body)), meios::load_options{}, sources, log);
}

bool resolves_to(const load_outcome &loaded, const std::filesystem::path &expected)
{
    if(!loaded)
    {
        UNSCOPED_INFO(static_cast<std::int32_t>(loaded.error().code) << ": " << loaded.error().message);
        return false;
    }
    if(loaded->robot.links.size() != 1 || loaded->robot.links.front().visuals.size() != 1)
        return false;
    const auto *mesh = std::get_if<meios::mesh<>>(&loaded->robot.links.front().visuals.front().geom.shape);
    std::error_code error;
    return mesh != nullptr && mesh->resolved_path && std::filesystem::equivalent(*mesh->resolved_path, expected, error);
}

}

TEST_CASE("a source layer configured at a filesystem root admits an include and a mesh anywhere beneath it", "[urdf][load][include][layer]")
{
    const include_tree::tree held;
    held.write("x/f.xacro", include_tree::binds("beneath_root"));
    const std::filesystem::path mesh = held.write("x/m.stl", "solid a\nendsolid a\n");

    const include_tree::expansion_result included = expand_under_root(held, held.root() / "x" / "f.xacro");
    if(!included)
        UNSCOPED_INFO(static_cast<std::int32_t>(included.error().code) << ": " << included.error().message);
    CHECK(include_tree::renders_link(included, "beneath_root"));
    CHECK(resolves_to(load_under_root(held, mesh), mesh));

    const include_tree::expansion_result missing = expand_under_root(held, held.root() / "x" / "missing.xacro");
    REQUIRE_FALSE(missing.has_value());
    INFO(missing.error().message);
    CHECK(missing.error().code == meios::diagnostic_code::unresolved_include);
}
