#include "error_sink.h"
#include "xacro_include_tree.h"
#include "zip_source_fixture.h"
#include "load_served_document_fixture.h"

#include <meios/source_zip/zip_errc.h>
#include <meios/source_zip/zip_input.h>
#include <meios/source_zip/zip_layout.h>
#include <meios/source_zip/zip_source.h>

#include <meios/io/source_lookup.h>
#include <meios/io/served_reference.h>

#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/diagnostic_code.h>
#include <meios/diagnostic/source_location.h>

#include <catch2/catch_test_macros.hpp>

#include <map>
#include <memory>
#include <string>
#include <vector>
#include <cstddef>
#include <utility>
#include <filesystem>
#include <string_view>
#include <system_error>

using zip_source_fixture::arm;
using zip_source_fixture::flipped;
using zip_source_fixture::archived;
using zip_source_fixture::opened_at;
using served_document_fixture::layered;
using served_document_fixture::mesh_bytes;

namespace
{

const meios::served_reference document{"arm", "urdf/arm.urdf"};

struct outcome
{
    bool opened;
    std::vector<std::string> packages;
    std::vector<std::error_code> failures;
    std::map<std::string, std::string> files;
    std::vector<error_sink_test::error_record> records;
};

meios::zip_source from_bytes(std::string archive, std::string name, meios::log_sink &log)
{
    return meios::zip_source{meios::zip_input::bytes(std::move(archive), std::move(name)), meios::zip_layout::by_folder(), log};
}

std::map<std::string, std::string> files_below(const std::filesystem::path &root)
{
    std::map<std::string, std::string> files;
    for(const std::filesystem::directory_entry &each : std::filesystem::recursive_directory_iterator(root))
        files.emplace(each.path().lexically_relative(root).generic_string(), each.is_directory() ? "a folder" : include_tree::read_file(each.path()));
    return files;
}

outcome unpacked_whole(meios::zip_source zip, const error_sink_test::error_sink &heard)
{
    outcome seen{zip.opened(), zip.packages(), {}, {}, {}};
    std::vector<std::string> asked = seen.packages;
    asked.push_back("arm");
    for(const std::string &package : asked)
    {
        const meios::source_lookup_result found = zip.try_locate(package, "");
        seen.failures.push_back(found ? std::error_code{} : found.error().native);
    }
    if(seen.opened)
        seen.files = files_below(zip_source_fixture::tree_of(zip));
    seen.records = heard.errors;
    return seen;
}

void alike(const outcome &file, const outcome &bytes)
{
    CHECK(bytes.opened == file.opened);
    CHECK(bytes.packages == file.packages);
    CHECK(bytes.failures == file.failures);
    CHECK(bytes.files == file.files);
    REQUIRE(bytes.records.size() == file.records.size());
    for(std::size_t at = 0; at < file.records.size(); ++at)
    {
        CHECK(bytes.records[at].code == file.records[at].code);
        CHECK(bytes.records[at].message == file.records[at].message);
        CHECK(bytes.records[at].loc.file == file.records[at].loc.file);
    }
}

}

TEST_CASE("every committed archive gives from memory what it gives from its file", "[io][zip][source]")
{
    std::size_t compared = 0;
    for(const std::filesystem::directory_entry &each : std::filesystem::recursive_directory_iterator(MEIOS_ZIP_FIXTURE_DIR))
    {
        if(each.path().extension() != ".zip")
            continue;
        const std::string name = each.path().generic_string();
        CAPTURE(name);
        error_sink_test::error_sink of_file;
        error_sink_test::error_sink of_bytes;
        const outcome file = unpacked_whole(opened_at(each.path(), of_file), of_file);
        alike(file, unpacked_whole(from_bytes(include_tree::read_file(each.path()), name, of_bytes), of_bytes));
        ++compared;
    }
    CHECK(compared > 40);
}

TEST_CASE("a load out of an archive in memory outlives the caller's bytes", "[io][zip][source]")
{
    layered stack;
    std::unique_ptr<std::string> held = std::make_unique<std::string>(archived(arm()));
    stack.source(from_bytes(*held, "robot.zip", stack.log()));
    held->assign(held->size(), 'x');
    held.reset();
    CHECK(mesh_bytes(stack.load(document), "a") == std::string("solid\0link", 10));
}

TEST_CASE("a record about an archive in memory names it as the caller did", "[io][zip][source]")
{
    const std::string texture = "arm/materials/textures/wood.png";
    error_sink_test::error_sink heard;
    meios::zip_source zip                    = from_bytes(flipped(archived(arm()), texture), "robot.zip", heard);
    const meios::source_lookup_result failed = zip.try_locate("arm", "urdf/arm.urdf");
    REQUIRE_FALSE(failed.has_value());
    CHECK(failed.error().native == meios::zip_errc::damaged_package);
    REQUIRE(heard.errors.size() == 1);
    CHECK(heard.errors.front().message.find("'robot.zip!/" + texture + '\'') != std::string::npos);
    CHECK(heard.errors.front().loc.file.generic_string() == "robot.zip!/" + texture);
}

TEST_CASE("bytes that are no archive are refused for what they are, not for a file of their name", "[io][zip][source]")
{
    for(const std::string bytes : {"", "solid text"})
    {
        CAPTURE(bytes);
        error_sink_test::error_sink heard;
        const meios::zip_source zip = from_bytes(bytes, "no/such/robot.zip", heard);
        CHECK_FALSE(zip.opened());
        meios::source_location at;
        at.file = "no/such/robot.zip";
        error_sink_test::one_record_at(heard, meios::diagnostic_code::unreadable_archive, at);
        error_sink_test::every_record_names(heard, "'no/such/robot.zip': it is not a readable zip archive");
    }
}

TEST_CASE("a name that is no printable text is shown escaped", "[io][zip][source]")
{
    error_sink_test::error_sink heard;
    CHECK_FALSE(from_bytes("", "robot\n\xff.zip", heard).opened());
    error_sink_test::every_record_names(heard, R"('robot\n\xff.zip')");
    CHECK(heard.errors.size() == 1);
}
