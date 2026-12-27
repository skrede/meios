#include "error_sink.h"
#include "xacro_include_tree.h"
#include "zip_source_fixture.h"

#include <meios/source_zip/zip_errc.h>
#include <meios/source_zip/zip_source.h>

#include <meios/io/entry_name.h>
#include <meios/io/source_lookup.h>

#include <meios/diagnostic/diagnostic_code.h>
#include <meios/diagnostic/operation_failure.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <fstream>
#include <optional>
#include <filesystem>

namespace
{

struct two_names
{
    std::string first;
    std::string second;
};

// The composed and the decomposed form of one letter, and its two cases.
const std::vector<two_names> pairs = {{"a\xcc\x8a", "\xc3\xa5"}, {"\xc3\x85", "\xc3\xa5"}};

bool one_file(const two_names &names)
{
    const include_tree::tree held;
    std::ofstream(held.root() / meios::detail::entry_path(names.first)) << 'x';
    return std::filesystem::exists(held.root() / meios::detail::entry_path(names.second));
}

std::string served(meios::zip_source &zip, const std::string &relative)
{
    const std::optional<std::filesystem::path> path = zip.path_of("arm", relative);
    return path ? include_tree::read_file(*path) : "unserved";
}

void refuses_the_package(meios::zip_source &zip, const error_sink_test::error_sink &heard, const std::string &second)
{
    const meios::source_lookup_result failed = zip.try_locate("arm", "urdf/arm.urdf");
    REQUIRE_FALSE(failed.has_value());
    CHECK(ends_lookup(failed.error()));
    CHECK(failed.error().native == meios::zip_errc::colliding_entry);
    REQUIRE(heard.errors.size() == 1);
    CHECK(heard.errors.front().code == meios::diagnostic_code::archive_entry_refused);
    CHECK(heard.errors.front().message.find("robot.zip!/arm/" + second + '\'') != std::string::npos);
    CHECK(std::filesystem::is_empty(zip_source_fixture::tree_of(zip)));
}

void served_or_refused(const two_names &relative, bool folded)
{
    CAPTURE(relative.first, relative.second, folded);
    const include_tree::tree held;
    error_sink_test::error_sink heard;
    std::vector<zip_source_fixture::entry> entries = zip_source_fixture::arm();
    entries.push_back({"arm/" + relative.first, "first"});
    entries.push_back({"arm/" + relative.second, "second"});
    meios::zip_source zip = zip_source_fixture::opened(held, entries, heard);
    REQUIRE(zip.opened());

    if(folded)
        return refuses_the_package(zip, heard, relative.second);
    CHECK(served(zip, relative.first) == "first");
    CHECK(served(zip, relative.second) == "second");
    CHECK(heard.errors.empty());
}

}

TEST_CASE("two names a disk takes for one refuse their package there and are two elsewhere", "[io][zip][source]")
{
    for(const two_names &names : pairs)
    {
        const bool folded = one_file(names);
        served_or_refused({"meshes/" + names.first + ".stl", "meshes/" + names.second + ".stl"}, folded);
        served_or_refused({names.first + "/one.stl", names.second + "/two.stl"}, folded);
        served_or_refused({"meshes/" + names.first, "meshes/" + names.second + "/two.stl"}, folded);
    }
}
