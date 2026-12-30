#include "sdf_load_fixture.h"
#include "zip_source_sides.h"
#include "zip_source_sweep.h"
#include "xacro_include_tree.h"
#include "zip_source_fixture.h"
#include "load_served_document_fixture.h"

#include <meios/sdf.h>

#include <meios/source_zip/zip_layout.h>

#include <meios/io/served_reference.h>

#include <catch2/catch_test_macros.hpp>

#include <set>
#include <string>
#include <vector>
#include <utility>
#include <filesystem>

using meios::zip_layout;
using record_leaves::leaf;
using record_leaves::leaf_kind;
using zip_source_sides::side;
using zip_source_sides::columns;
using zip_source_sides::compared;
using zip_source_fixture::entry;
using served_document_fixture::layered;

namespace
{

const std::string top = "bb8-1a2b/";
const std::filesystem::path fixtures(MEIOS_SDF_FIXTURE_DIR);
const meios::served_reference document{"bb8", "model.sdf"};
const std::vector<std::vector<zip_layout>> modes{{zip_layout::by_folder("bb8-1a2b")}, {zip_layout::one_package("bb8", "bb8-1a2b/bb8")}, {zip_layout::by_manifest()}};

std::vector<entry> shipped()
{
    std::vector<entry> files;
    for(const std::string name : {"bb8/package.xml", "bb8/model.sdf", "bb8/meshes/shell.stl", "bb8/meshes/pendulum.stl"})
        files.push_back({name, include_tree::read_file(fixtures / name)});
    return files;
}

std::string packed(std::vector<entry> files)
{
    for(entry &one : files)
        one.name.insert(0, top);
    return zip_source_fixture::archived(files);
}

side judged_side(load_outcome made, std::vector<std::string> shown, std::vector<std::string> roots)
{
    if(!made)
        FAIL(made.error().message);
    CHECK(whole(made));
    return {{std::move(made), {}}, std::move(shown), std::move(roots)};
}

side from_stack(layered &stack, std::vector<std::string> shown, std::vector<std::string> roots)
{
    load_outcome made = meios::load_sdf(document, meios::sdf_load_options{}, stack.sources(), stack.log());
    CHECK(stack.log().size() == 0);
    return judged_side(std::move(made), std::move(shown), std::move(roots));
}

side from_directory(const include_tree::tree &held, layered &stack)
{
    for(const entry &one : shipped())
        held.write("unpacked/" + one.name, one.bytes);
    stack.directory(held.root() / "unpacked");
    const std::vector<std::string> spelled = zip_source_sweep::spellings(held.root() / "unpacked");
    return from_stack(stack, spelled, spelled);
}

side from_zip(const include_tree::tree &held, layered &stack, const std::string &archive, const std::vector<zip_layout> &mode)
{
    const std::vector<std::string> roots = zip_source_sides::opened_into(stack, held, archive, mode);
    return from_stack(stack, {(held.root() / "robot.zip").generic_string() + "!/" + top}, roots);
}

std::string calls_from(layered &stack)
{
    noting_sink sink;
    CHECK(meios::load_sdf_into(document, meios::sdf_load_options{}, stack.sources(), sink, stack.log()).claims == meios::all_claims);
    std::string calls;
    for(const std::string &call : sink.calls)
        calls += (calls.empty() ? "" : ", ") + call;
    return calls;
}

struct alteration
{
    std::string file;
    std::vector<std::pair<std::string, std::string>> edits;
    std::vector<std::string> found_at;
};

std::string altered(std::string text, const std::vector<std::pair<std::string, std::string>> &edits)
{
    for(const auto &[from, to] : edits)
    {
        const std::string::size_type at = text.find(from);
        REQUIRE(at != std::string::npos);
        text.replace(at, from.size(), to);
    }
    return text;
}

std::vector<std::string> wrong_leaves(const side &zip, const side &directory)
{
    std::vector<std::string> names;
    for(const leaf &one : zip_source_sides::judged(zip, directory, columns::equal).wrong)
        names.push_back(one.at);
    return names;
}

const std::string sourced = "<bb8:source kind=\"cad\" file=\"shell.step\"/>";

const std::vector<alteration> alterations{
        {"bb8/model.sdf", {{"\"weighed\"", "\"guessed\""}}, {"robot.extensions[0].text"}},
        {"bb8/model.sdf",
         {{sourced, ""}, {"0</ixy>", "0" + sourced + "</ixy>"}},
         {"robot.extensions[1].attributes[0].loc", "robot.extensions[1].attributes[1].loc", "robot.extensions[1].loc", "robot.extensions[1].anchor.path"}},
        {"bb8/model.sdf", {{"<bb8:belt ", "<bb8:belt  "}}, {"robot.extensions[6].children[1].attributes[0].loc"}},
        {"bb8/meshes/pendulum.stl", {{"pendulum", "carrier"}}, {"robot.links[2].visuals[0].geom.shape.resolved_path"}}};

}

TEST_CASE("an SDF description gives equal records from a directory and from its zip, in every layout", "[io][zip][sdf]")
{
    for(const std::vector<zip_layout> &mode : modes)
    {
        CAPTURE(&mode - modes.data());
        const include_tree::tree held;
        layered plain;
        layered zipped;
        const side directory = from_directory(held, plain);
        const side zip       = from_zip(held, zipped, packed(shipped()), mode);
        CHECK(compared(zip, directory, columns::equal) == std::set<leaf_kind>{leaf_kind::location, leaf_kind::file});
        CHECK(zip.made.loaded->claims == directory.made.loaded->claims);
        for(const side &one : {directory, zip})
        {
            CHECK(served_document_fixture::mesh_bytes(one.made, "sphere") == include_tree::read_file(fixtures / "bb8/meshes/shell.stl"));
            CHECK(served_document_fixture::mesh_bytes(one.made, "pendulum") == include_tree::read_file(fixtures / "bb8/meshes/pendulum.stl"));
        }
    }
}

TEST_CASE("a sink gets the same calls of an SDF description from a directory and from its zip", "[io][zip][sdf]")
{
    const std::string expected = "robot bb8, link sphere, link carrier, link pendulum, joint drive, joint s2s, "
                                 "frame __model__, frame sphere, frame carrier, frame pendulum, frame drive, frame s2s, "
                                 "extension source, extension source, extension source, extension rolling_contact, extension sensor, "
                                 "extension source, extension actuator, extension potentiometer, floating root sphere, finish";
    const include_tree::tree held;
    layered plain;
    from_directory(held, plain);
    CHECK(calls_from(plain) == expected);
    for(const std::vector<zip_layout> &mode : modes)
    {
        CAPTURE(&mode - modes.data());
        layered zipped;
        zip_source_sides::opened_into(zipped, held, packed(shipped()), mode);
        CHECK(calls_from(zipped) == expected);
    }
}

TEST_CASE("an SDF description loads by its path as it does from a source", "[io][zip][sdf]")
{
    const include_tree::tree held;
    layered plain;
    const side directory = from_directory(held, plain);
    meios::sdf_load_options opts;
    opts.package_roots                     = {fixtures};
    const std::vector<std::string> spelled = zip_source_sweep::spellings(fixtures);
    const side by_path                     = judged_side(meios::load_sdf(fixtures / "bb8" / "model.sdf", opts), spelled, spelled);
    CHECK(compared(by_path, directory, columns::equal) == std::set<leaf_kind>{leaf_kind::location, leaf_kind::file});
    CHECK(by_path.made.loaded->claims == directory.made.loaded->claims);
}

TEST_CASE("a zip whose description or mesh was changed differs from the directory where the change is", "[io][zip][sdf]")
{
    for(const alteration &one : alterations)
    {
        CAPTURE(one.file, one.found_at);
        std::vector<entry> files = shipped();
        for(entry &file : files)
            if(file.name == one.file)
                file.bytes = altered(file.bytes, one.edits);
        const include_tree::tree held;
        layered plain;
        layered zipped;
        const side directory = from_directory(held, plain);
        CHECK(wrong_leaves(from_zip(held, zipped, packed(files), modes.front()), directory) == one.found_at);
    }
}
