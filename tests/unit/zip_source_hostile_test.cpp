#include "error_sink.h"
#include "xacro_include_tree.h"
#include "zip_source_fixture.h"
#include "load_asset_places_fixture.h"
#include "load_served_document_fixture.h"

#include <meios/source_zip/zip_errc.h>
#include <meios/source_zip/zip_source.h>

#include <meios/io/source_handle.h>
#include <meios/io/served_reference.h>

#include <meios/detail/utf8.h>

#include <meios/diagnostic/diagnostic_code.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <filesystem>
#include <string_view>

using zip_source_fixture::arm;
using zip_source_fixture::blames;
using zip_source_fixture::archived;
using zip_source_fixture::committed;
using zip_source_fixture::opened_at;
using zip_source_fixture::complete_copy;
using asset_places_fixture::noted;
using asset_places_fixture::attempt;
using asset_places_fixture::slashed;
using served_document_fixture::layered;
using served_document_fixture::mesh_bytes;

namespace
{

struct row
{
    constexpr row(std::string_view archive, std::string_view at, std::string_view why, meios::diagnostic_code as = meios::diagnostic_code::archive_entry_refused)
            : file(archive)
            , entry(at)
            , reason(why)
            , code(as)
    {
    }

    std::string_view file;
    std::string_view entry;
    std::string_view reason;
    meios::diagnostic_code code;
};

constexpr row rows[] = {
        {"escaping", "../outside.txt", "`..`"},
        {"escaping_inner", "arm/../../outside.txt", "`..`"},
        {"absolute", "/outside.txt", "slash"},
        {"drive", "C:/outside.txt", "drive"},
        {"backslash", R"(arm\..\..\outside.txt)", "backslash"},
        {"dot_dot_inside", "arm/meshes/../urdf/extra.urdf", "`..`"},
        {"empty_name", "", "empty"},
        {"link", "arm/meshes/extra.stl", "symbolic link"},
        {"link_dos_host", "arm/meshes/extra.stl", "symbolic link"},
        {"device_node", "arm/meshes/extra.stl", "neither"},
        {"duplicate", "arm/meshes/link.stl", "already"},
        {"duplicate_dot_slash", "./arm/meshes/link.stl", "already"},
        {"case_collision", "arm/meshes/LINK.stl", "case"},
        {"case_collision_folder", "arm/Meshes/extra.stl", "case"},
        {"file_and_folder", "arm/meshes/link.stl/extra.stl", "both"},
        {"directory_bit_on_file", "arm/meshes/extra.stl", "disagree"},
        {"directory_with_data", "arm/extra/", "holds data"},
        {"encrypted", "arm/meshes/extra.stl", "encrypted"},
        {"unsupported_method", "arm/meshes/extra.stl", "method"},
        {"reserved_name", "arm/meshes/aux.stl", "device name"},
        {"trailing_dot", "arm/meshes/extra.", "ending in a dot"},
        {"trailing_space", "arm/meshes/extra ", "a space"},
        {"colon", "arm/meshes/link.stl:stream", "Windows"},
        {"question_mark", "arm/meshes/extra?.stl", "Windows"},
        {"control_byte", R"(arm/meshes/a\n\x1b[2Jrobot.zip: all is well)", "control"},
        {"nul_byte", R"(arm/meshes/extra.stl\x00.txt)", "control"},
        {"invalid_utf8", R"(arm/\xc0\xae\xc0\xae/extra.stl)", "UTF-8"},
        {"over_file_ceiling", "arm/meshes/extra.stl", "ceiling of 1073741824", meios::diagnostic_code::archive_limit_exceeded},
};

const meios::served_reference document{"arm", "urdf/arm.urdf"};

bool printable(std::string_view text)
{
    for(std::size_t at = 0; at < text.size();)
    {
        const meios::detail::utf8_point point = meios::detail::decode_utf8(text, at);
        if(point.value == meios::detail::malformed_utf8 || point.value < 0x20)
            return false;
        at += point.length;
    }
    return true;
}

void refused_at_open(const std::filesystem::path &archive, const row &expected)
{
    error_sink_test::error_sink heard;
    const meios::zip_source zip = opened_at(archive, heard);
    CHECK_FALSE(zip.opened());
    CHECK(zip.packages().empty());
    REQUIRE(heard.errors.size() == 1);

    const error_sink_test::error_record &record = heard.errors.front();
    const std::string shown                     = archive.filename().string() + "!/" + std::string(expected.entry);
    INFO(record.message);
    CHECK(record.code == expected.code);
    const std::size_t named = record.message.find(shown + '\'');
    REQUIRE(named != std::string::npos);
    CHECK(record.message.find(expected.reason, named + shown.size()) != std::string::npos);
    CHECK(slashed(record.loc.file.string()).ends_with(slashed(shown)));
    CHECK(printable(record.message));
}

void refuses_a_load(const std::filesystem::path &archive, const include_tree::tree &held, const std::filesystem::path &low)
{
    layered stack;
    stack.source(opened_at(archive, stack.log())).directory(low);
    const attempt made = stack.load(document);
    REQUIRE_FALSE(made.loaded.has_value());
    CHECK(blames(made, meios::zip_errc::refused_archive));
    CHECK(statement_of(stack.sources().layers().front()).directories.empty());
    for(const noted &record : made.records)
        CHECK_FALSE(asset_places_fixture::names(record, held.root() / "low"));
}

}

TEST_CASE("every committed hostile archive is judged by a row", "[io][zip][source]")
{
    zip_source_fixture::covers_every_archive(rows, "hostile");
}

TEST_CASE("a hostile archive is refused whole at open, naming the entry", "[io][zip][source]")
{
    for(const row &each : rows)
    {
        CAPTURE(each.file);
        refused_at_open(committed("hostile", each.file), each);
    }
}

TEST_CASE("a hostile archive refuses the load above a complete copy of the package", "[io][zip][source]")
{
    const include_tree::tree held;
    const std::filesystem::path low = complete_copy(held);
    layered alone;
    REQUIRE(mesh_bytes(alone.directory(low).load(document), "a") == "low");
    for(const row &each : rows)
    {
        CAPTURE(each.file);
        refuses_a_load(committed("hostile", each.file), held, low);
    }
}

TEST_CASE("one hostile entry refuses the archive wherever it stands and whichever package holds it", "[io][zip][source]")
{
    const include_tree::tree held;
    const std::filesystem::path low = complete_copy(held);
    for(const std::string hostile : {"arm/aux", "base/aux", "aux"})
    {
        CAPTURE(hostile);
        std::vector<zip_source_fixture::entry> last = arm();
        last.push_back({hostile, "x"});
        std::vector<zip_source_fixture::entry> first = arm();
        first.insert(first.begin(), {hostile, "x"});
        for(const std::filesystem::path &archive : {held.write("last.zip", archived(last)), held.write("first.zip", archived(first))})
        {
            refused_at_open(archive, {"", hostile, "device name"});
            refuses_a_load(archive, held, low);
        }
    }
}
