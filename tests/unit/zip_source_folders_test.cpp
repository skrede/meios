#include "error_sink.h"
#include "xacro_include_tree.h"
#include "zip_source_fixture.h"
#include "zip_source_limits_fixture.h"

#include <meios/source_zip/zip_errc.h>
#include <meios/source_zip/zip_layout.h>
#include <meios/source_zip/zip_source.h>
#include <meios/source_zip/zip_options.h>

#include <meios/io/source_lookup.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <optional>
#include <filesystem>

using meios::zip_layout;
using zip_source_fixture::archived;
using zip_source_limits_fixture::opens;
using zip_source_limits_fixture::refuses;
using zip_source_limits_fixture::ceilings;

namespace
{

using entries = std::vector<zip_source_fixture::entry>;

const std::string manifest = "<package><name>arm</name></package>";

entries files(const std::vector<std::string> &names)
{
    entries made;
    for(const std::string &name : names)
        made.push_back({name, name.ends_with("package.xml") ? manifest : name.ends_with('/') ? "" : "solid"});
    return made;
}

std::string chain(std::size_t depth)
{
    std::string folders;
    for(std::size_t level = 0; level < depth; ++level)
        folders += "a/";
    return folders;
}

// Each file in a folder of its own directly below the prefix.
entries apart(const std::string &prefix, std::size_t count)
{
    entries made;
    for(std::size_t number = 0; number < count; ++number)
        made.push_back({prefix + std::to_string(number) + "/link.stl", ""});
    return made;
}

}

TEST_CASE("names may imply as many folders as an archive may list entries and no more", "[io][zip][source]")
{
    const meios::zip_options options = ceilings(100, 1000, 3);
    for(const zip_layout &layout : {zip_layout::by_folder(), zip_layout::by_manifest(), zip_layout::one_package("bot")})
    {
        CHECK(opens(archived(files({"arm/package.xml", "arm/a/link.stl", "arm/b/link.stl"})), options, layout));
        CHECK(opens(archived(files({"arm/package.xml", "arm/a/b/link.stl"})), options, layout));
        refuses(archived(files({"arm/package.xml", "arm/a/link.stl", "arm/b/c/link.stl"})), options, "arm/b/c/link.stl", "3 folders", layout);
        refuses(archived(files({"arm/package.xml", "arm/a/b/c/link.stl"})), options, "arm/a/b/c/link.stl", "3 folders", layout);
        refuses(archived(files({"arm/package.xml", "arm/a/b/c/d/"})), options, "arm/a/b/c/d/", "3 folders", layout);
    }
}

TEST_CASE("a folder that many names imply counts once", "[io][zip][source]")
{
    const meios::zip_options options = ceilings(100, 1000, 4);
    CHECK(opens(archived(files({"arm/a/b/c/1.stl", "arm/a/b/c/2.stl", "arm/a/b/3.stl", "arm/a/b/c/4.stl"})), options));
    refuses(archived(files({"arm/a/b/c/1.stl", "arm/a/b/c/2.stl", "arm/a/d/3.stl"})), options, "arm/a/d/3.stl", "4 folders");
}

TEST_CASE("a folder the archive lists counts as an entry alone, wherever it is listed", "[io][zip][source]")
{
    const meios::zip_options options = ceilings(100, 1000, 3);
    CHECK(opens(archived(files({"arm/a/b/c/link.stl", "arm/"})), options));
    CHECK(opens(archived(files({"arm/a/", "arm/a/b/c/link.stl", "arm/"})), options));
    CHECK(opens(archived(files({"./arm/", "./arm/a/b/c/link.stl"})), options));
    refuses(archived(files({"arm/a/b/c/d/link.stl", "arm/"})), options, "arm/a/b/c/d/link.stl", "3 folders");
}

TEST_CASE("names that imply more folders than the default ceiling refuse an archive of few entries", "[io][zip][source]")
{
    CHECK(opens(archived(apart("", 65'536)), meios::zip_options()));
    refuses(archived(apart("arm/", 65'536)), meios::zip_options(), "arm/9999/link.stl", "65536 folders");

    entries deep;
    for(std::size_t number = 0; number < 600; ++number)
        deep.push_back({"arm/" + std::to_string(number) + '/' + chain(120) + "link.stl", ""});
    error_sink_test::error_sink heard;
    const include_tree::tree held;
    CHECK_FALSE(zip_source_fixture::opened(held, deep, heard).opened());
}

TEST_CASE("a name may have as many elements as the limit and no more", "[io][zip][source]")
{
    const meios::zip_options options;
    CHECK(opens(archived(files({"arm/" + chain(126) + "link.stl", "./arm/" + chain(127)})), options));
    refuses(archived(files({"arm/" + chain(127) + "link.stl"})), options, "arm/" + chain(127) + "link.stl", "128 elements");
    refuses(archived(files({"arm/" + chain(128)})), options, "arm/" + chain(128), "128 elements");
}

TEST_CASE("a package as deep as the limit allows is removed with its source", "[io][zip][source]")
{
    const std::string deepest = chain(126) + "link.stl";
    const include_tree::tree held;
    error_sink_test::error_sink heard;
    std::optional<meios::zip_source> zip = zip_source_fixture::opened(held, files({"arm/" + deepest}), heard);
    REQUIRE(zip->opened());
    const std::filesystem::path scratch = zip_source_fixture::tree_of(*zip).parent_path();
    REQUIRE(std::filesystem::exists(scratch));

    // Windows may refuse so long a path, with its own cause; the folders made until then have to go too.
    const meios::source_lookup_result found = zip->try_locate("arm", deepest);
    CHECK((found ? found->has_value() : found.error().native.category() != meios::zip_category()));
    zip.reset();
    CHECK_FALSE(std::filesystem::exists(scratch));
}
