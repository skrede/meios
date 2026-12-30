#include "sdf_load_fixture.h"

#include <meios/urdf.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <variant>
#include <optional>
#include <algorithm>
#include <filesystem>
#include <string_view>

using meios::strictness;
using meios::completeness;
using meios::missing_asset;
using meios::plugin_policy;
using meios::diagnostic_code;

namespace
{

const std::string bare_link = "<link name=\"base\"/>";
const std::string plugged   = in_model(bare_link + "\n<plugin name=\"drive\" filename=\"libdrive.so\"/>");
const std::string trailing  = in_model(bare_link + "\n") + "trailing";

// The reference stands on line 2.
std::filesystem::path mesh_document(const include_tree::tree &held, const std::string &uri)
{
    held.write("models/p/a.stl", "solid a\nendsolid a\n");
    return written(held, in_link("<visual name=\"shell\"><geometry><mesh>\n<uri>" + uri + "</uri></mesh></geometry></visual>"));
}

std::optional<std::string> found_mesh(const load_outcome &loaded)
{
    REQUIRE(loaded.has_value());
    return std::get<meios::mesh<double>>(loaded->robot.links.at(0).visuals.at(0).geom.shape).resolved_path;
}

void check_refused(const load_outcome &loaded, diagnostic_code code, const std::filesystem::path &file)
{
    REQUIRE_FALSE(loaded.has_value());
    CHECK(loaded.error().code == code);
    CHECK(loaded.error().loc.file == file);
    CHECK(loaded.error().loc.line > 0);
    CHECK(std::ranges::count(loaded.error().diagnostics, code, &meios::captured_diagnostic::code) == 1);
}

void check_message(const load_outcome &loaded, diagnostic_code code, std::string_view message)
{
    REQUIRE_FALSE(loaded.has_value());
    CHECK(loaded.error().code == code);
    CHECK(loaded.error().message == message);
}

void check_warned(const load_outcome &loaded, diagnostic_code code, completeness withdrawn)
{
    REQUIRE(loaded.has_value());
    REQUIRE(loaded->diagnostics.size() == 1);
    CHECK(loaded->diagnostics.front().code == code);
    CHECK(loaded->diagnostics.front().loc.line == 2);
    CHECK(loaded->claims == (meios::all_claims & ~withdrawn));
}

}

TEST_CASE("a file without a robot is refused in its own name, and the log hears of it once", "[sdf][load_sdf]")
{
    const include_tree::tree held;
    for(const refused_text &one : texts_without_a_robot())
    {
        INFO('\'' << one.text << '\'');
        const std::filesystem::path file = written(held, one.text);
        check_refused(meios::load_sdf(file), one.code, file);
        meios::log_sink silent;
        meios::capturing_log_sink log(silent);
        const load_outcome logged = meios::load_sdf(file, meios::sdf_load_options{}, log);
        check_refused(logged, one.code, file);
        CHECK(log.records().size() == logged.error().diagnostics.size());
    }
}

TEST_CASE("a path that cannot be read is refused as load_urdf refuses it", "[sdf][load_sdf]")
{
    const include_tree::tree held;
    for(const std::filesystem::path &path : unreadable_paths(held))
    {
        INFO(path);
        const load_outcome as_sdf  = meios::load_sdf(path);
        const load_outcome as_urdf = meios::load_urdf(path);
        REQUIRE_FALSE(as_sdf.has_value());
        REQUIRE_FALSE(as_urdf.has_value());
        CHECK(as_sdf.error().code == diagnostic_code::cannot_open);
        CHECK(as_sdf.error().code == as_urdf.error().code);
        CHECK(as_sdf.error().loc.file == path);
        CHECK(meios::to_string(as_sdf.error().loc) == meios::to_string(as_urdf.error().loc));
        CHECK(as_sdf.error().message == as_urdf.error().message);
        CHECK(as_sdf.error().diagnostics.size() == as_urdf.error().diagnostics.size());
    }
}

TEST_CASE("a mesh is found below the directory of packages that the options name", "[sdf][load_sdf]")
{
    const include_tree::tree held;
    meios::sdf_load_options opts;
    opts.package_roots = {held.root() / "models"};
    for(const std::string uri : {"model://p/a.stl", "package://p/a.stl"})
    {
        INFO(uri);
        const load_outcome loaded             = meios::load_sdf(mesh_document(held, uri), opts);
        const std::optional<std::string> file = found_mesh(loaded);
        CHECK(whole(loaded));
        REQUIRE(file);
        CHECK(std::filesystem::equivalent(*file, held.root() / "models" / "p" / "a.stl"));
    }
}

TEST_CASE("a mesh that is not found refuses the load unless the options ask for less", "[sdf][load_sdf]")
{
    const include_tree::tree held;
    const std::filesystem::path file = mesh_document(held, "model://p/a.stl");
    const load_outcome refused       = meios::load_sdf(file);
    check_refused(refused, diagnostic_code::unresolved_asset, file);
    CHECK(refused.error().loc.line == 2);

    meios::sdf_load_options opts;
    opts.on_missing           = missing_asset::warn;
    const load_outcome warned = meios::load_sdf(file, opts);
    check_warned(warned, diagnostic_code::unresolved_asset, completeness::deployment_complete);
    CHECK_FALSE(found_mesh(warned));

    opts.on_missing          = missing_asset::skip;
    const load_outcome quiet = meios::load_sdf(file, opts);
    REQUIRE(quiet.has_value());
    CHECK(quiet->diagnostics.empty());
    CHECK(quiet->claims == (meios::all_claims & ~completeness::deployment_complete));
}

TEST_CASE("a plugin refuses the load unless the options drop it", "[sdf][load_sdf]")
{
    const include_tree::tree held;
    const std::filesystem::path file = written(held, plugged);
    check_refused(meios::load_sdf(file), diagnostic_code::plugin_refused, file);

    meios::sdf_load_options opts;
    opts.plugins = plugin_policy::drop;
    check_warned(meios::load_sdf(file, opts), diagnostic_code::plugin_dropped, completeness::none);
}

TEST_CASE("text after the document refuses the load unless the options ask for less", "[sdf][load_sdf]")
{
    const include_tree::tree held;
    const std::filesystem::path file = written(held, trailing);
    check_refused(meios::load_sdf(file), diagnostic_code::trailing_content, file);

    meios::sdf_load_options opts;
    opts.strict = strictness::warn;
    check_warned(meios::load_sdf(file, opts), diagnostic_code::trailing_content, completeness::parsed);

    opts.strict              = strictness::skip;
    const load_outcome quiet = meios::load_sdf(file, opts);
    REQUIRE(quiet.has_value());
    CHECK(quiet->diagnostics.empty());
    CHECK(quiet->claims == (meios::all_claims & ~completeness::parsed));
}

TEST_CASE("a load of the other format is refused by a message that names its function, and any other root is not", "[sdf][load_sdf]")
{
    const include_tree::tree held;
    const std::filesystem::path sdf   = written(held, in_model(bare_link));
    const std::filesystem::path urdf  = held.write("arm.urdf", include_tree::robot("<link name=\"base\"/>"));
    const std::filesystem::path other = held.write("arm.launch", "<launch/>");
    REQUIRE(meios::load_sdf(sdf).has_value());
    REQUIRE(meios::load_urdf(urdf).has_value());

    check_message(meios::load_urdf(sdf), diagnostic_code::non_robot_root, "expected a <robot> root element, found <sdf>; load_sdf reads an SDF document");
    check_message(meios::load_sdf(urdf), diagnostic_code::unexpected_root, "the root element is <robot>, and an SDF document has <sdf>; load_urdf reads a URDF document");
    check_message(meios::load_urdf(other), diagnostic_code::non_robot_root, "expected a <robot> root element, found <launch>");
    check_message(meios::load_sdf(other), diagnostic_code::unexpected_root, "the root element is <launch>, and an SDF document has <sdf>");
}
