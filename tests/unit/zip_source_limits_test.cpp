#include "error_sink.h"
#include "xacro_include_tree.h"
#include "zip_source_fixture.h"

#include <meios/source_zip/zip_errc.h>
#include <meios/source_zip/zip_source.h>
#include <meios/source_zip/zip_options.h>

#include <meios/io/source_lookup.h>

#include <meios/diagnostic/diagnostic_code.h>

#include <catch2/catch_test_macros.hpp>

#include <miniz.h>

#include <limits>
#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <filesystem>
#include <string_view>

using zip_source_fixture::opened;
using zip_source_fixture::archived;
using zip_source_fixture::deflated;
using zip_source_fixture::declaring;

namespace
{

using entries = std::vector<zip_source_fixture::entry>;

constexpr std::uint64_t largest = std::numeric_limits<std::uint64_t>::max();

meios::zip_options ceilings(std::uint64_t file_bytes, std::uint64_t total_bytes, std::uint64_t count)
{
    meios::zip_options options;
    options.file_bytes  = file_bytes;
    options.total_bytes = total_bytes;
    options.entries     = count;
    return options;
}

bool opens(const std::string &archive, const meios::zip_options &options)
{
    const include_tree::tree held;
    error_sink_test::error_sink heard;
    const meios::zip_source zip = opened(held, archive, options, heard);
    CHECK(zip.opened() == heard.errors.empty());
    return zip.opened();
}

// An empty entry stands for a refusal that names the archive alone.
void refuses(const std::string &archive, const meios::zip_options &options, const std::string &entry, std::string_view ceiling)
{
    const include_tree::tree held;
    error_sink_test::error_sink heard;
    const meios::zip_source zip = opened(held, archive, options, heard);
    CHECK_FALSE(zip.opened());
    REQUIRE(heard.errors.size() == 1);

    const error_sink_test::error_record &record = heard.errors.front();
    const std::string shown                     = entry.empty() ? "robot.zip" : "robot.zip!/" + entry;
    INFO(record.message);
    CHECK(record.code == meios::diagnostic_code::archive_limit_exceeded);
    CHECK(record.message.find(shown + '\'') != std::string::npos);
    CHECK((record.message.find("!/") == std::string::npos) == entry.empty());
    CHECK(record.message.find("ceiling of " + std::string(ceiling)) != std::string::npos);
    CHECK(record.loc.file.generic_string().ends_with(shown));
}

entries of_sizes(const std::vector<std::size_t> &sizes)
{
    entries made;
    for(const std::size_t size : sizes)
        made.push_back({"arm/" + std::to_string(made.size()) + ".stl", std::string(size, 's')});
    return made;
}

entries many(std::size_t count)
{
    return of_sizes(std::vector<std::size_t>(count, 1));
}

// Each entry declares its size in a zip64 field alone: APPNOTE 4.5.3 has 32 bits of ones refer the reader there.
std::string declaring_in_zip64(const std::vector<std::uint64_t> &sizes)
{
    mz_zip_archive zip;
    mz_zip_zero_struct(&zip);
    REQUIRE(mz_zip_writer_init_heap(&zip, 0, 0));
    const std::string text(64, 's');
    for(std::size_t number = 0; number < sizes.size(); ++number)
    {
        std::string field("\1\0\x08\0", 4);
        for(std::uint32_t shift = 0; shift < 64; shift += 8)
            field += static_cast<char>(sizes[number] >> shift & 0xff);
        const std::string name = "arm/" + std::to_string(number) + ".stl";
        REQUIRE(mz_zip_writer_add_mem_ex_v2(&zip, name.c_str(), text.data(), text.size(), nullptr, 0, MZ_BEST_COMPRESSION, 0, 0, nullptr, nullptr, 0, field.data(),
                                            static_cast<mz_uint>(field.size())));
    }
    std::string archive = zip_source_fixture::finished(zip);
    for(std::size_t number = 0; number < sizes.size(); ++number)
        archive = declaring(archive, "arm/" + std::to_string(number) + ".stl", 0xffffffff);
    return archive;
}

}

TEST_CASE("a file may declare as many bytes as the ceiling for one and no more", "[io][zip][source]")
{
    const meios::zip_options options = ceilings(100, 1000, 10);
    CHECK(opens(archived(of_sizes({99, 100})), options));
    refuses(archived(of_sizes({99, 101, 102})), options, "arm/1.stl", "100 bytes");
}

TEST_CASE("the files of an archive may declare as many bytes together as the ceiling for all and no more", "[io][zip][source]")
{
    const meios::zip_options options = ceilings(150, 200, 10);
    CHECK(opens(archived(of_sizes({100, 99})), options));
    CHECK(opens(archived(of_sizes({100, 100, 0})), options));
    refuses(archived(of_sizes({100, 101})), options, "arm/1.stl", "200 bytes");
    refuses(archived(of_sizes({100, 100, 1})), options, "arm/2.stl", "200 bytes");
}

TEST_CASE("an archive may list as many entries as the ceiling, folders and empty files among them", "[io][zip][source]")
{
    const meios::zip_options options = ceilings(100, 1000, 3);
    const entries three              = {{"arm/", ""}, {"arm/empty.stl", ""}, {"arm/link.stl", "solid"}};
    const include_tree::tree held;
    error_sink_test::error_sink heard;
    meios::zip_source zip                            = opened(held, archived(three), options, heard);
    const std::optional<std::filesystem::path> empty = zip.path_of("arm", "empty.stl");
    REQUIRE(empty.has_value());
    CHECK(std::filesystem::file_size(*empty) == 0);

    CHECK(opens(archived(many(2)), options));
    refuses(archived(many(4)), options, "", "3");
    refuses(archived({{"../outside.txt", "x"}, {"a", ""}, {"b", ""}, {"c", ""}}), options, "", "3");
}

TEST_CASE("data past the declared size refuses the package, however late it comes", "[io][zip][source]")
{
    const std::string archive = deflated(of_sizes({100'000}));
    const include_tree::tree held;
    error_sink_test::error_sink heard;
    CHECK(opened(held, archive, meios::zip_options(), heard).path_of("arm", "0.stl").has_value());

    for(const std::uint32_t declared : {0U, 40'000U, 99'999U})
    {
        CAPTURE(declared);
        meios::zip_source zip                    = opened(held, declaring(archive, "arm/0.stl", declared), meios::zip_options(), heard);
        const meios::source_lookup_result failed = zip.try_locate("arm", "0.stl");
        REQUIRE_FALSE(failed.has_value());
        CHECK(failed.error().native == meios::zip_errc::oversized_entry);
        CHECK(std::filesystem::is_empty(zip_source_fixture::tree_of(zip)));
    }
}

TEST_CASE("declared sizes near the largest number do not wrap the total to a small one", "[io][zip][source]")
{
    const meios::zip_options options = ceilings(largest, largest, 10);
    CHECK(opens(declaring_in_zip64({largest}), options));
    CHECK(opens(declaring_in_zip64({largest - 1, 1}), options));
    refuses(declaring_in_zip64({largest, 1}), options, "arm/1.stl", std::to_string(largest));
    refuses(declaring_in_zip64({1, largest}), options, "arm/1.stl", std::to_string(largest));
}

TEST_CASE("a ceiling given as zero is the default one", "[io][zip][source]")
{
    const meios::zip_options standard;
    CHECK(standard.file_bytes == 1'073'741'824);
    CHECK(standard.total_bytes == 4'294'967'296);
    CHECK(standard.entries == 65'536);

    constexpr std::uint32_t gibibyte = 1 << 30;
    std::string full                 = deflated(of_sizes({64, 64, 64, 64, 1}));
    for(const std::string name : {"arm/0.stl", "arm/1.stl", "arm/2.stl", "arm/3.stl"})
        full = declaring(full, name, gibibyte);
    const std::string four = declaring(full, "arm/4.stl", 0);

    for(const meios::zip_options &options : {standard, ceilings(0, 0, 0)})
    {
        CHECK(opens(four, options));
        refuses(full, options, "arm/4.stl", "4294967296 bytes");
        refuses(declaring(four, "arm/2.stl", gibibyte + 1), options, "arm/2.stl", "1073741824 bytes");
    }
}

TEST_CASE("an archive of as many entries as the default ceiling opens, and one more refuses it", "[io][zip][source]")
{
    CHECK(opens(archived(many(65'536)), meios::zip_options()));
    const std::string over = archived(many(65'537));
    refuses(over, meios::zip_options(), "", "65536");
    refuses(over, ceilings(0, 0, 0), "", "65536");
}
