#include "xacro_include_tree.h"
#include "colcon_install_tree.h"

#include <meios/ros/ros_package_source.h>

#include <meios/urdf.h>

#include <meios/io/source_stack.h>

#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/diagnostic_code.h>
#include <meios/diagnostic/capturing_log_sink.h>
#include <meios/diagnostic/captured_diagnostic.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <algorithm>
#include <filesystem>
#include <string_view>

namespace
{

using load_outcome = meios::expected<meios::load_result, meios::load_error>;

colcon_install::packages pp_and_qq()
{
    return {{"pp", {{"urdf/c.xacro", include_tree::binds("p_urdf_c")}, {"config/v.yaml", "name: y_v\n"}}}, {"qq", {{"urdf/a.xacro", include_tree::binds("q_a")}}}};
}

load_outcome load_through_index(const include_tree::tree &held, const std::filesystem::path &install, std::string_view body, meios::capturing_log_sink &log)
{
    meios::source_stack sources{meios::ros_package_source({}, {install / "pp", install / "qq"}, log)};
    return meios::load(held.write("doc/robot.xacro", include_tree::robot(body)), meios::load_options{}, sources, log);
}

load_outcome load_through_prefix(const include_tree::tree &held, const std::filesystem::path &prefix, std::string_view body)
{
    held.write("W/share/ament_index/resource_index/packages/pp", "");
    held.write("W/share/pp/urdf/c.xacro", include_tree::binds("p_urdf_c"));
    const include_tree::working_directory here(held.root());
    meios::log_sink silent;
    meios::capturing_log_sink log{silent};
    meios::source_stack sources{meios::ros_package_source({}, {prefix}, log)};
    return meios::load(held.write("doc/robot.xacro", include_tree::robot(body)), meios::load_options{}, sources, log);
}

std::string only_link(const load_outcome &loaded)
{
    if(!loaded)
    {
        UNSCOPED_INFO(static_cast<int>(loaded.error().code) << ": " << loaded.error().message);
        return {};
    }
    return loaded->robot.links.size() == 1 ? loaded->robot.links.front().name : std::string{};
}

}

TEST_CASE("a find include of an isolated symlink install loads through the ament index with no package root", "[ros][load][include][link]")
{
    const include_tree::tree held;
    const std::filesystem::path install = colcon_install::isolated(held, pp_and_qq());
    if(install.empty())
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }

    meios::log_sink silent;
    meios::capturing_log_sink log{silent};
    REQUIRE(only_link(load_through_index(held, install, include_tree::include("$(find pp)/urdf/c.xacro") + "<link name=\"${leaf}\"/>", log)) == "p_urdf_c");
}

TEST_CASE("the find command through a relative or dotted ament prefix renders the prefix as it was configured", "[ros][load][find]")
{
    const include_tree::tree held;
    const std::filesystem::path dotted = held.root() / "." / "W";

    CHECK(only_link(load_through_prefix(held, "W", "<link name=\"$(find pp)\"/>")) == "W/share/pp");
    CHECK(only_link(load_through_prefix(held, dotted, "<link name=\"$(find pp)\"/>")) == (dotted / "share" / "pp").generic_string());
}

TEST_CASE("an include the find command leads through a relative ament prefix reads its file from a document outside the working directory", "[ros][load][find][include]")
{
    const include_tree::tree held;
    CHECK(only_link(load_through_prefix(held, "W", include_tree::include("$(find pp)/urdf/c.xacro") + "<link name=\"${leaf}\"/>")) == "p_urdf_c");
}

#ifdef MEIOS_HAS_YAML
TEST_CASE("an auxiliary document a find of the ament index names is outside every admitting directory with no package root", "[ros][load][yaml][link]")
{
    const include_tree::tree held;
    const std::filesystem::path install = colcon_install::isolated(held, pp_and_qq());
    if(install.empty())
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }

    meios::log_sink silent;
    meios::capturing_log_sink log{silent};
    const load_outcome loaded                             = load_through_index(held, install, "<link name=\"${xacro.load_yaml('$(find pp)/config/v.yaml')['name']}\"/>", log);
    const std::vector<meios::captured_diagnostic> records = log.records();
    CHECK(only_link(loaded).empty());
    REQUIRE_FALSE(loaded.has_value());
    REQUIRE(std::ranges::count(records, meios::diagnostic_code::uncontained_asset, &meios::captured_diagnostic::code) == 1);
}
#endif
