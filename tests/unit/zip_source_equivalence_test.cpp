#include "record_leaves.h"
#include "zip_source_sides.h"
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
#include <filesystem>

using meios::zip_layout;
using record_leaves::leaf_kind;
using zip_source_sides::side;
using zip_source_fixture::entry;
using asset_places_fixture::attempt;
using zip_equivalence_fixture::top;
using zip_equivalence_fixture::description;
using served_document_fixture::layered;

namespace
{

const std::vector<std::vector<zip_layout>> modes{
        {zip_layout::by_folder("robots-1a2b")}, {zip_layout::one_package("arm", "robots-1a2b/arm"), zip_layout::one_package("hand", "robots-1a2b/hand")}, {zip_layout::by_manifest()}};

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
    const std::vector<std::string> roots = zip_source_sides::opened_into(stack, held, zip_source_fixture::archived(description), mode);
    return {loaded(stack), {(held.root() / "robot.zip").generic_string() + "!/" + top}, roots};
}

std::set<leaf_kind> compared(const side &zip, const side &directory)
{
    return zip_source_sides::compared(zip, directory, zip_source_sides::columns::may_differ);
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
