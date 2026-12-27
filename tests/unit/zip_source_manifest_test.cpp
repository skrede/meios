#include "xacro_include_tree.h"
#include "zip_source_fixture.h"
#include "load_asset_places_fixture.h"
#include "load_served_document_fixture.h"

#include <meios/source_zip/zip_errc.h>
#include <meios/source_zip/zip_layout.h>
#include <meios/source_zip/zip_source.h>

#include <meios/io/source_lookup.h>
#include <meios/io/served_reference.h>

#include <meios/diagnostic/level.h>
#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/diagnostic_code.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <algorithm>
#include <string_view>

using meios::zip_layout;
using asset_places_fixture::noted;
using zip_source_fixture::entry;
using zip_source_fixture::opened;
using zip_source_fixture::flipped;
using zip_source_fixture::archived;
using zip_source_fixture::deflated;
using zip_source_fixture::declaring;
using served_document_fixture::layered;

namespace
{

using names = std::vector<std::string>;

struct opening
{
    names packages;
    std::vector<noted> records;
};

entry manifest(const std::string &folder, std::string_view name)
{
    return {folder + "package.xml", "<package><name>" + std::string(name) + "</name></package>"};
}

opening open(const std::string &archive)
{
    const include_tree::tree held;
    std::vector<noted> records;
    meios::log_sink_f log{asset_places_fixture::recorder{records}};
    const meios::zip_source zip = opened(held, archive, zip_layout::by_manifest(), log);
    CHECK(zip.opened() == std::ranges::none_of(records, [](const noted &one) { return one.level == meios::level::error; }));
    return {zip.packages(), records};
}

names listed(const std::vector<entry> &entries)
{
    const opening made = open(archived(entries));
    CHECK(made.records.empty());
    return made.packages;
}

void warns_once(const std::vector<entry> &entries, std::string_view shown, std::string_view reason)
{
    const opening made = open(archived(entries));
    CHECK(made.packages == names{"arm"});
    REQUIRE(made.records.size() == 1);
    INFO(made.records.front().message);
    CHECK(made.records.front().level == meios::level::warn);
    CHECK(made.records.front().message.find(std::string(shown) + '\'') != std::string::npos);
    CHECK(made.records.front().message.find(reason) != std::string::npos);
    CHECK(made.records.front().loc.file.generic_string().ends_with(shown));
}

void refuses(const std::string &archive, meios::diagnostic_code code, std::string_view at, const names &named)
{
    const opening made = open(archive);
    CHECK(made.packages.empty());
    REQUIRE(made.records.size() == 1);
    const noted &record = made.records.front();
    INFO(record.message);
    CHECK(record.code == code);
    CHECK(record.loc.file.generic_string().ends_with("robot.zip!/" + std::string(at)));
    REQUIRE(record.cause.has_value());
    CHECK(record.cause->native == meios::zip_errc::refused_archive);
    std::size_t from = 0;
    for(const std::string &each : named)
    {
        from = record.message.find(each, from);
        CHECK(from != std::string::npos);
    }
}

}

TEST_CASE("a folder with a manifest is a package of the name it gives, at any depth", "[io][zip]")
{
    const include_tree::tree held;
    const std::vector<entry> workspace = {manifest("arm-1a2b/", " arm\n"),
                                          {"arm-1a2b/urdf/arm.urdf", asset_places_fixture::part_writing("package://hand/meshes/palm.stl")},
                                          manifest("ws/src/hand-main/", "hand"),
                                          {"ws/src/hand-main/meshes/palm.stl", "solid palm"},
                                          {"ws/src/notes.txt", "in no package"}};
    CHECK(listed(workspace) == names{"arm", "hand"});

    layered stack;
    stack.source(opened(held, archived(workspace), zip_layout::by_manifest(), stack.log()));
    const asset_places_fixture::attempt made = stack.load(meios::served_reference{"arm", "urdf/arm.urdf"});
    CHECK(served_document_fixture::mesh_bytes(made, "a") == "solid palm");
    CHECK(made.records.empty());
}

TEST_CASE("a manifest below a package makes no package, except below one at the archive's root", "[io][zip]")
{
    const std::vector<entry> nested = {manifest("arm/test/", "arm_test"), manifest("arm/A/deep/", "deep"), manifest("arm/", "arm"), manifest("arm-b/", "arm_b")};
    CHECK(listed(nested) == names{"arm", "arm_b"});

    std::vector<entry> rooted = nested;
    rooted.push_back(manifest("./", "top"));
    CHECK(listed(rooted) == names{"arm", "arm_b", "top"});

    const include_tree::tree held;
    meios::log_sink silent;
    const meios::zip_source zip = opened(held, archived(rooted), zip_layout::by_manifest(), silent);
    CHECK(zip.answers("top", "arm/test/package.xml"));
    CHECK(zip.answers("arm", "test/package.xml"));
    CHECK_FALSE(zip.answers("arm", "../package.xml"));
}

TEST_CASE("only a file named package.xml makes a package by manifest", "[io][zip]")
{
    CHECK(listed({}).empty());
    CHECK(listed({{"arm/manifest.xml", "<package/>"}, {"hand/Package.xml", "x"}, {"base/package.xml/", ""}, {"leg/package.xml.in", "x"}}).empty());
}

TEST_CASE("a CATKIN_IGNORE file hides its folder and all below it, and at the archive's root that package alone", "[io][zip]")
{
    const std::vector<entry> hidden = {{"old/CATKIN_IGNORE", ""}, manifest("old/", "old"), manifest("old/Arm/", "older"), manifest("arm/", "arm")};
    CHECK(listed(hidden) == names{"arm"});
    CHECK(listed({manifest("", "top"), {"CATKIN_IGNORE", ""}, manifest("arm/", "arm")}) == names{"arm"});
    CHECK(listed({manifest("arm/", "arm"), {"arm/CATKIN_IGNORE/", ""}, manifest("hand/", "hand"), {"hand/catkin_ignore", ""}}) == names{"arm", "hand"});

    const opening made = open(flipped(archived(hidden), "old/package.xml"));
    CHECK(made.packages == names{"arm"});
    CHECK(made.records.empty());
}

TEST_CASE("a manifest that gives no name is one warning, and its folder and what lies below are not listed", "[io][zip]")
{
    warns_once({{"bad/package.xml", "<package><name>bad"}, manifest("bad/below/", "below"), manifest("arm/", "arm")}, "robot.zip!/bad/package.xml", "could not parse");
    warns_once({manifest("arm/", "arm"), {"./bad/package.xml", ""}}, "robot.zip!/./bad/package.xml", "could not parse");
    warns_once({manifest("arm/", "arm"), {"package.xml", "<package/>"}}, "robot.zip!/package.xml", "holds no <name>");
}

TEST_CASE("two packages of one name refuse the archive, naming both folders in its order", "[io][zip]")
{
    const meios::diagnostic_code refused = meios::diagnostic_code::archive_entry_refused;
    refuses(archived({manifest("z/", "arm"), manifest("ws/a/", "arm")}), refused, "ws/a/package.xml", {"'z'", "'ws/a'", "same name"});
    refuses(archived({manifest("a/", "arm"), manifest("", "arm")}), refused, "package.xml", {"'a'", "root", "same name"});
    refuses(archived({manifest("a/", "arm"), manifest("b/", "ARM")}), refused, "b/package.xml", {"'arm'", "'a'", "'ARM'", "'b'", "letter case"});
}

TEST_CASE("a manifest whose name cannot be a folder's refuses the archive", "[io][zip]")
{
    for(const std::string_view name : {"../x", "..", "a/b", "a/", "/tmp", "a\\b", "C:", "CON", "arm.", "a?"})
        refuses(archived({manifest("ok/", "ok"), manifest("arm/", name)}), meios::diagnostic_code::archive_entry_refused, "arm/package.xml", {'\'' + std::string(name) + '\''});
}

TEST_CASE("a manifest may hold 8 MiB and no more, and one with damaged data refuses the archive", "[io][zip]")
{
    constexpr std::size_t ceiling = 8 * 1024 * 1024;
    entry large                   = manifest("arm/", "arm");
    large.bytes.resize(ceiling, ' ');
    CHECK(open(deflated({large})).packages == names{"arm"});

    large.bytes += ' ';
    const std::string small = archived({manifest("arm/", "arm"), {"arm/mesh.stl", "solid"}});
    refuses(deflated({large}), meios::diagnostic_code::archive_limit_exceeded, "arm/package.xml", {"8388609", "8388608"});
    refuses(declaring(small, "arm/package.xml", 3), meios::diagnostic_code::archive_limit_exceeded, "arm/package.xml", {"3 bytes"});
    refuses(flipped(small, "arm/package.xml"), meios::diagnostic_code::unreadable_archive, "arm/package.xml", {"damaged"});
    CHECK(open(flipped(small, "arm/mesh.stl")).packages == names{"arm"});
}
