#include "record_leaves.h"
#include "zip_source_sweep.h"
#include "xacro_include_tree.h"
#include "zip_source_fixture.h"
#include "load_asset_places_fixture.h"
#include "load_served_document_fixture.h"
#include "zip_source_equivalence_fixture.h"

#include <meios/urdf.h>

#include <meios/source_zip/zip_layout.h>

#include <meios/io/served_reference.h>

#include <meios/diagnostic/missing_asset.h>

#include <catch2/catch_test_macros.hpp>

#include <set>
#include <string>
#include <vector>
#include <cstddef>
#include <utility>
#include <filesystem>

using meios::zip_layout;
using record_leaves::leaf;
using record_leaves::leaf_kind;
using zip_source_fixture::entry;
using asset_places_fixture::attempt;
using zip_equivalence_fixture::top;
using zip_equivalence_fixture::description;
using served_document_fixture::layered;

namespace
{

const std::vector<std::vector<zip_layout>> modes{
        {zip_layout::by_folder("robots-1a2b")}, {zip_layout::one_package("arm", "robots-1a2b/arm"), zip_layout::one_package("hand", "robots-1a2b/hand")}, {zip_layout::by_manifest()}};

struct side
{
    attempt made;
    // Every spelling of what stands before a package's name in a location, and in a path on disk.
    std::vector<std::string> shown;
    std::vector<std::string> roots;
};

attempt loaded(layered &stack)
{
    meios::urdf_load_options opts;
    opts.on_missing = meios::missing_asset::warn;
    attempt made    = stack.load(meios::served_reference{"arm", "urdf/arm.xacro"}, opts);
    if(!made.loaded)
        FAIL(made.loaded.error().message);
    return made;
}

side from_directory(const include_tree::tree &held, layered &stack)
{
    const std::filesystem::path root = held.root() / "ws" / top;
    for(const entry &one : description)
        held.write("ws/" + one.name, one.bytes);
    stack.directory(held.root() / "ws" / "robots-1a2b");
    const std::vector<std::string> spelled = zip_source_sweep::spellings(root.parent_path());
    return {loaded(stack), spelled, spelled};
}

side from_zip(const include_tree::tree &held, layered &stack, const std::vector<zip_layout> &mode)
{
    const std::string archive = zip_source_fixture::archived(description);
    std::vector<std::string> roots;
    for(const zip_layout &layout : mode)
    {
        meios::zip_source zip = zip_source_fixture::opened(held, archive, layout, stack.log());
        for(const std::string &spelled : zip_source_sweep::spellings(zip_source_fixture::tree_of(zip)))
            roots.push_back(spelled);
        stack.source(std::move(zip));
    }
    return {loaded(stack), {(held.root() / "robot.zip").generic_string() + "!/" + top}, roots};
}

bool starts_with_one(const std::string &text, const std::vector<std::string> &prefixes)
{
    return zip_source_sweep::without(text, prefixes) != asset_places_fixture::slashed(text);
}

bool same_below(const std::string &zipped, const std::vector<std::string> &after, const std::string &plain, const std::vector<std::string> &before)
{
    return starts_with_one(plain, before) && starts_with_one(zipped, after) && zip_source_sweep::without(zipped, after) == zip_source_sweep::without(plain, before);
}

// A column counts in the expanded text, where a package's directory has another length.
std::string without_column(const std::string &location)
{
    return location.substr(0, location.rfind(':'));
}

// Only these kinds may differ, each in its own way; a plain value never does.
bool differs_as_it_may(const side &zip, const std::string &zipped, const side &directory, const leaf &plain)
{
    switch(plain.kind)
    {
        case leaf_kind::location:
            return same_below(without_column(zipped), zip.shown, without_column(plain.text), directory.shown);
        case leaf_kind::file:
            return same_below(zipped, zip.roots, plain.text, directory.roots) && include_tree::read_file(zipped) == include_tree::read_file(plain.text);
        case leaf_kind::reference:
            return same_below(zipped, {"package://"}, plain.text, directory.roots);
        case leaf_kind::foreign:
            return same_below(zipped, zip.roots, plain.text, directory.roots);
        case leaf_kind::value:
            break;
    }
    return false;
}

void judge(const side &zip, const leaf &zipped, const side &directory, const leaf &plain)
{
    INFO(plain.at << ": '" << zipped.text << "' for '" << plain.text << '\'');
    CHECK(zipped.at == plain.at);
    CHECK(zipped.kind == plain.kind);
    if(zipped.text != plain.text)
        CHECK(differs_as_it_may(zip, zipped.text, directory, plain));
    else
        CHECK((plain.kind != leaf_kind::location && plain.kind != leaf_kind::file));
}

std::set<leaf_kind> compared(const side &zip, const side &directory)
{
    const record_leaves::leaves zipped = record_leaves::leaves_of(zip.made.loaded->robot);
    const record_leaves::leaves plain  = record_leaves::leaves_of(directory.made.loaded->robot);
    REQUIRE(zipped.size() == plain.size());
    std::set<leaf_kind> differing;
    for(std::size_t at = 0; at < plain.size(); ++at)
    {
        judge(zip, zipped[at], directory, plain[at]);
        if(zipped[at].text != plain[at].text)
            differing.insert(plain[at].kind);
    }
    return differing;
}

}

TEST_CASE("a description gives equal records from a directory and from its zip, in every layout", "[io][zip]")
{
    for(const std::vector<zip_layout> &mode : modes)
    {
        CAPTURE(&mode - modes.data());
        const include_tree::tree held;
        layered plain;
        layered zipped;
        const side directory = from_directory(held, plain);
        const side zip       = from_zip(held, zipped, mode);
        CHECK(directory.made.loaded->robot.links.size() == 4);
        CHECK(compared(zip, directory) == std::set<leaf_kind>{leaf_kind::location, leaf_kind::file, leaf_kind::reference, leaf_kind::foreign});
        CHECK(zip.made.loaded->claims == directory.made.loaded->claims);
        REQUIRE(directory.made.records.size() == 1);
        REQUIRE(zip.made.records.size() == 1);
        CHECK(zip.made.records.front().message == directory.made.records.front().message);
        CHECK(zip.made.records.front().code == directory.made.records.front().code);
    }
}
