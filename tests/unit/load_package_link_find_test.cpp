#include "xacro_include_tree.h"
#include "colcon_install_tree.h"

#include <meios/urdf.h>

#include <meios/io/source_stack.h>
#include <meios/io/bundle_source.h>
#include <meios/io/package_source.h>
#include <meios/io/resolved_asset.h>
#include <meios/io/directory_source.h>

#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/diagnostic_code.h>
#include <meios/diagnostic/capturing_log_sink.h>
#include <meios/diagnostic/captured_diagnostic.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstdint>
#include <utility>
#include <optional>
#include <algorithm>
#include <filesystem>
#include <string_view>

namespace
{

using load_outcome = meios::expected<meios::load_result, meios::load_error>;

struct find_read
{
    std::string find;
    std::string reference;
    std::string name;
    meios::diagnostic_code reference_refusal;
};

struct logged_load
{
    load_outcome outcome;
    bool uncontained_recorded;
};

class caller_layer
{
public:
    caller_layer(const std::filesystem::path &root, meios::log_sink &log)
            : m_held(root, log)
    {
    }

    static meios::capability_descriptor capabilities()
    {
        return {meios::source_kind::directory, false};
    }

    std::optional<meios::resolved_asset> locate(std::string_view package, std::string_view relative)
    {
        return m_held.locate(package, relative);
    }

    std::optional<std::filesystem::path> path_of(std::string_view package, std::string_view relative) const
    {
        return m_held.path_of(package, relative);
    }

    bool answers(std::string_view package, std::string_view relative) const
    {
        return m_held.answers(package, relative);
    }

private:
    meios::bundle_source m_held;
};

colcon_install::packages pp_files()
{
    return {{"pp", {{"urdf/c.xacro", include_tree::binds("p_urdf_c")}, {"config/v.yaml", "name: y_v\n"}}}};
}

std::string reading(std::string_view filename)
{
    return include_tree::include(filename) + "<link name=\"${leaf}\"/>";
}

#ifdef MEIOS_HAS_YAML
std::string yaml_name(std::string_view spec)
{
    return "<link name=\"${xacro.load_yaml('" + std::string(spec) + "')['name']}\"/>";
}
#endif

std::vector<find_read> find_led_reads(meios::diagnostic_code auxiliary_refusal)
{
    const std::string by_reference           = reading("package://pp/urdf/c.xacro");
    const meios::diagnostic_code uncontained = meios::diagnostic_code::uncontained_asset;
    std::vector<find_read> reads{{reading("$(find pp)/urdf/c.xacro"), by_reference, "p_urdf_c", uncontained},
                                 {"<xacro:property name=\"d\" value=\"$(find pp)\"/>" + reading("${d}/urdf/c.xacro"), by_reference, "p_urdf_c", uncontained}};
#ifdef MEIOS_HAS_YAML
    reads.push_back({yaml_name("$(find pp)/config/v.yaml"), yaml_name("package://pp/config/v.yaml"), "y_v", auxiliary_refusal});
#else
    static_cast<void>(auxiliary_refusal);
#endif
    return reads;
}

template<typename Layer>
logged_load load_through(const include_tree::tree &held, const std::filesystem::path &share, const std::string &body)
{
    meios::log_sink silent;
    meios::capturing_log_sink log{silent};
    meios::source_stack sources{Layer{share, log}};
    load_outcome outcome = meios::load_urdf(held.write("doc/robot.xacro", include_tree::robot(body)), meios::urdf_load_options{}, sources, log);
    return {std::move(outcome), std::ranges::count(log.records(), meios::diagnostic_code::uncontained_asset, &meios::captured_diagnostic::code) > 0};
}

std::string only_link(const load_outcome &loaded)
{
    if(!loaded)
    {
        UNSCOPED_INFO(static_cast<std::int32_t>(loaded.error().code) << ": " << loaded.error().message);
        return {};
    }
    return loaded->robot.links.size() == 1 ? loaded->robot.links.front().name : std::string{};
}

bool refused_alike(const logged_load &by_find, const logged_load &by_reference, meios::diagnostic_code reference_refusal)
{
    const bool both_refused = only_link(by_find.outcome).empty() && only_link(by_reference.outcome).empty() && !by_find.outcome && !by_reference.outcome;
    const bool coded        = both_refused && by_find.outcome.error().code == meios::diagnostic_code::uncontained_asset && by_reference.outcome.error().code == reference_refusal;
    return coded && by_find.uncontained_recorded && by_reference.uncontained_recorded;
}

}

TEST_CASE("a find a bundle answers refuses a file linked out of the bundle as its package reference does, an include, a held find and an auxiliary document alike",
          "[urdf][load][include][yaml][bundle][link]")
{
    const include_tree::tree held;
    const std::filesystem::path share = colcon_install::merged(held, pp_files());
    if(share.empty())
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }

    const load_outcome included = load_through<meios::bundle_source>(held, share, reading("package://pp/urdf/c.xacro")).outcome;
    REQUIRE_FALSE(included.has_value());
    CHECK(included.error().code == meios::diagnostic_code::uncontained_asset);
    for(const find_read &read : find_led_reads(meios::diagnostic_code::uncontained_asset))
    {
        INFO(read.find);
        CHECK(refused_alike(load_through<meios::bundle_source>(held, share, read.find), load_through<meios::bundle_source>(held, share, read.reference), read.reference_refusal));
    }
}

TEST_CASE("a find a directory layer answers reads its symlink-installed file with no package root, an include, a held find and an auxiliary document alike",
          "[urdf][load][include][yaml][directory][link]")
{
    const include_tree::tree held;
    const std::filesystem::path share = colcon_install::merged(held, pp_files());
    if(share.empty())
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }

    for(const find_read &read : find_led_reads(meios::diagnostic_code::uncontained_asset))
    {
        INFO(read.find);
        CHECK(only_link(load_through<meios::directory_source>(held, share, read.find).outcome) == read.name);
    }
}

TEST_CASE("a find a caller's own layer answers refuses a file linked out of its root as its package reference does, though the layer reports itself a directory layer",
          "[urdf][load][include][yaml][link]")
{
    const include_tree::tree held;
    const std::filesystem::path share = colcon_install::merged(held, pp_files());
    if(share.empty())
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }

    // A layer answering no typed lookup reports its refusal to the auxiliary document as a miss; only an include asks the
    // layers again whether the file is there.
    for(const find_read &read : find_led_reads(meios::diagnostic_code::unresolved_asset))
    {
        INFO(read.find);
        CHECK(refused_alike(load_through<caller_layer>(held, share, read.find), load_through<caller_layer>(held, share, read.reference), read.reference_refusal));
    }
}
