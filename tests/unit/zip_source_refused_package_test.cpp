#include "error_sink.h"
#include "xacro_include_tree.h"
#include "zip_source_fixture.h"

#include <meios/source_zip/zip_errc.h>
#include <meios/source_zip/zip_layout.h>
#include <meios/source_zip/zip_source.h>

#include <meios/io/source_lookup.h>
#include <meios/io/package_source.h>

#include <meios/diagnostic/diagnostic_code.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <optional>
#include <filesystem>
#include <string_view>

using meios::zip_layout;
using zip_source_fixture::archived;

namespace
{

// What stands in the served place makes the package fail as a whole, with no entry at fault.
void names_the_folder(const std::vector<zip_source_fixture::entry> &entries, const zip_layout &layout, std::string_view shown)
{
    CAPTURE(shown);
    const include_tree::tree held;
    error_sink_test::error_sink heard;
    meios::zip_source zip = zip_source_fixture::opened(held, archived(entries), layout, heard);
    REQUIRE(zip.opened());
    std::filesystem::create_directories(zip_source_fixture::tree_of(zip) / "arm" / "in_the_way");

    const meios::source_lookup_result failed = zip.try_locate("arm", "");
    REQUIRE_FALSE(failed.has_value());
    CHECK(failed.error().native.category() != meios::zip_category());
    REQUIRE(heard.errors.size() == 1);
    const error_sink_test::error_record &record = heard.errors.front();
    INFO(record.message);
    const std::string whole = (held.root() / "robot.zip").generic_string() + std::string(shown);
    CHECK(record.code == meios::diagnostic_code::asset_write_failed);
    CHECK(record.message.starts_with("could not unpack '" + whole + "': "));
    CHECK(record.message.ends_with("; nothing of package 'arm' is served"));
    CHECK(record.loc.file.generic_string() == whole);
    const std::optional<meios::detail::blamed_failure> blamed = meios::detail::layer_traits<meios::zip_source>::blamed(zip);
    REQUIRE(blamed.has_value());
    CHECK(blamed->shown == whole);
}

}

TEST_CASE("a package refused as a whole is named by the folder it has in the archive", "[io][zip][source]")
{
    names_the_folder({{"arm/link.stl", "solid"}}, zip_layout::by_folder(), "!/arm");
    names_the_folder({{"ws/src/arm/link.stl", "solid"}}, zip_layout::by_folder("ws/src"), "!/ws/src/arm");
    names_the_folder({{"arm-1a2b/link.stl", "solid"}}, zip_layout::one_package("arm", "arm-1a2b"), "!/arm-1a2b");
    names_the_folder({{"vendor/x/package.xml", "<package><name>arm</name></package>"}}, zip_layout::by_manifest(), "!/vendor/x");
}

TEST_CASE("a package of no entries is named by its folder too", "[io][zip][source]")
{
    names_the_folder({{"ws/src/arm/", ""}}, zip_layout::by_folder("ws/src"), "!/ws/src/arm");
    names_the_folder({{"ws/arm-1a2b/", ""}}, zip_layout::one_package("arm", "ws/arm-1a2b"), "!/ws/arm-1a2b");
}

TEST_CASE("a package at the archive's root is named by the archive alone", "[io][zip][source]")
{
    names_the_folder({{"link.stl", "solid"}}, zip_layout::one_package("arm"), "");
    names_the_folder({{"./link.stl", "solid"}}, zip_layout::one_package("arm"), "");
    names_the_folder({{"package.xml", "<package><name>arm</name></package>"}}, zip_layout::by_manifest(), "");
    names_the_folder({}, zip_layout::one_package("arm"), "");
}
