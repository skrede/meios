#include "xacro_include_tree.h"
#include "ros_package_fixture.h"

#include <meios/ros/ros_package_source.h>

#include <meios/io/source_stack.h>
#include <meios/io/source_lookup.h>
#include <meios/io/directory_source.h>

#include <meios/diagnostic/level.h>
#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/diagnostic_code.h>
#include <meios/diagnostic/source_location.h>
#include <meios/diagnostic/operation_failure.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <utility>
#include <algorithm>
#include <filesystem>
#include <string_view>

namespace
{

struct level_recorder final : public meios::log_sink
{
    std::vector<std::pair<meios::level, std::string>> heard;

    using meios::log_sink::log;

    void log(meios::level lvl, const std::string &message) override
    {
        heard.emplace_back(lvl, message);
    }

    void log(meios::level lvl, const meios::source_location &, const std::string &message) override
    {
        heard.emplace_back(lvl, message);
    }

    std::size_t count(meios::level lvl, std::string_view fragment) const
    {
        return static_cast<std::size_t>(std::count_if(heard.begin(), heard.end(), [&](const auto &one) { return one.first == lvl && one.second.find(fragment) != std::string::npos; }));
    }
};

level_recorder heard_reading(const std::string &filename)
{
    const include_tree::tree held;
    const std::filesystem::path root = held.root() / "ws";
    held.write("ws/p/package.xml", "<package><name>p</name></package>");
    held.write("ws/p/urdf/a.xacro", include_tree::binds("in_package"));
    level_recorder log;
    meios::source_stack sources{meios::directory_source{root, log}, meios::ros_package_source({root}, {}, log)};
    const include_tree::expansion_result out = include_tree::expand_text(include_tree::reads_leaf(filename), held.root() / "doc" / "robot.xacro", sources, log);
    for(const auto &[lvl, message] : log.heard)
        UNSCOPED_INFO(meios::to_string(lvl) << ": " << message);
    CHECK(include_tree::renders_link(out, "in_package"));
    return log;
}

}

TEST_CASE("a find-led include notes once the lower layer that holds the same package path", "[ros][link]")
{
    const level_recorder log = heard_reading("$(find p)/urdf/a.xacro");
    CHECK(log.count(meios::level::info, "\"p/urdf/a.xacro\" also resolved by lower-precedence layer 1") == 1);
    CHECK(log.count(meios::level::info, "also resolved") == 1);
}

TEST_CASE("a find-led include whose rest climbs notes no lower layer", "[ros][link]")
{
    CHECK(heard_reading("$(find p)/urdf/../urdf/a.xacro").count(meios::level::info, "also resolved") == 0);
}

TEST_CASE("a lookup a directory layer answered is not refused by a lower ROS layer that would reject it", "[ros][link]")
{
    const include_tree::tree held;
    const std::filesystem::path root   = held.root() / "ws";
    const std::filesystem::path entry  = root / "ros";
    const std::filesystem::path target = held.write("ws/q/a.xacro", include_tree::binds("in_root"));
    held.write("ws/p/plain.xacro", include_tree::binds("plain"));
    held.write("ws/ros/p/package.xml", "<package><name>p</name></package>");
    held.write("ws/ros/p/plain.xacro", include_tree::binds("plain"));
    std::filesystem::create_directories(root / "p" / "urdf");
    std::filesystem::create_directories(entry / "p" / "urdf");
    if(!include_tree::linked(target, root / "p" / "urdf" / "a.xacro") || !include_tree::linked(target, entry / "p" / "urdf" / "a.xacro"))
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }
    for(const std::string_view filename : {"$(find p)/urdf/a.xacro", "package://p/urdf/a.xacro"})
        DYNAMIC_SECTION(filename)
        {
            level_recorder log;
            meios::source_stack sources{meios::directory_source{root, log}, meios::ros_package_source({entry}, {}, log)};
            const std::string text = include_tree::robot(include_tree::include("package://p/plain.xacro") + include_tree::include(filename) + "<link name=\"${leaf}\"/>");
            meios::eval_scope scope;
            const include_tree::expansion_result out = meios::expand(text, scope, sources, held.root() / "doc" / "robot.xacro", meios::expansion_limits{}, meios::eval_policy::fail, {}, log,
                                                                     meios::include_options{}, {root});
            for(const auto &[lvl, message] : log.heard)
                UNSCOPED_INFO(meios::to_string(lvl) << ": " << message);
            CHECK(include_tree::renders_link(out, "in_root"));
            CHECK(log.count(meios::level::error, "") == 0);
            CHECK(log.count(meios::level::info, "\"p/plain.xacro\" also resolved") == 1);
            CHECK(log.count(meios::level::info, "\"p/urdf/a.xacro\" also resolved") == 0);
        }
}

TEST_CASE("a ROS package lookup whose relative part is rooted names no file, even one inside the package", "[ros][link]")
{
    const include_tree::tree held;
    const std::filesystem::path base = ros_test::ros1_package(held.root() / "ws" / "p", "p");
    level_recorder log;
    meios::ros_package_source source({held.root() / "ws"}, {}, log);
    REQUIRE(source.locate("p", ros_test::mesh).has_value());
    const std::string rooted = (base / ros_test::mesh).generic_string();
    CHECK_FALSE(source.locate("p", rooted).has_value());
    CHECK_FALSE(source.answers("p", rooted));
    CHECK_FALSE(source.path_of("p", rooted).has_value());
    CHECK(log.count(meios::level::error, "escapes the configured source root") == 2);
}

TEST_CASE("a ROS layer's package file linked out of every root ends the lookup, and a lower layer's copy is not read", "[ros][link]")
{
    const include_tree::tree held;
    const std::filesystem::path ws = held.root() / "ws";
    held.write("ws/p/package.xml", "<package><name>p</name></package>");
    held.write("r2/p/part.xacro", include_tree::binds("lower"));
    if(!include_tree::linked(held.write("outside/part.xacro", include_tree::binds("outside")), ws / "p" / "part.xacro"))
        SKIP("this host cannot create a symlink");
    level_recorder log;
    meios::source_stack sources{meios::ros_package_source({ws}, {}, log), meios::directory_source{held.root() / "r2", log}};

    const include_tree::expansion_result out = include_tree::expand_text(include_tree::reads_leaf("package://p/part.xacro"), held.root() / "doc" / "robot.xacro", sources, log);
    CHECK_FALSE(include_tree::renders_link(out, "lower"));
    REQUIRE_FALSE(out.has_value());
    CHECK(out.error().code == meios::diagnostic_code::uncontained_asset);
    meios::ros_package_source alone({ws}, {}, log);
    const meios::source_lookup_result refused = alone.try_locate("p", "part.xacro");
    REQUIRE_FALSE(refused.has_value());
    CHECK(refused.error().operation == meios::operation_kind::contain);
}
