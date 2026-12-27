#include "zip_source_sweep.h"
#include "xacro_include_tree.h"
#include "zip_source_fixture.h"
#include "load_asset_places_fixture.h"
#include "load_served_document_fixture.h"

#include <meios/urdf.h>

#include <meios/source_zip/zip_input.h>
#include <meios/source_zip/zip_layout.h>
#include <meios/source_zip/zip_source.h>

#include <meios/io/served_reference.h>

#include <meios/diagnostic/level.h>
#include <meios/diagnostic/load_error.h>
#include <meios/diagnostic/diagnostic_code.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <utility>
#include <filesystem>

using include_tree::robot;
using include_tree::include;
using zip_source_fixture::entry;
using zip_source_fixture::archived;
using asset_origin_fixture::mesh;
using asset_origin_fixture::link_of;
using asset_places_fixture::attempt;
using served_document_fixture::layered;

namespace
{

// The document is arm/urdf/arm.xacro. The first record stands at the given entry and line, or names its file in the
// message alone.
struct row
{
    std::string defect;
    std::vector<entry> entries;
    meios::diagnostic_code code;
    std::string where;
};

const meios::served_reference document{"arm", "urdf/arm.xacro"};

row with(std::string defect, const std::string &body, std::vector<entry> others, meios::diagnostic_code code, std::string where)
{
    others.push_back({"arm/urdf/arm.xacro", robot('\n' + body)});
    return {std::move(defect), std::move(others), code, std::move(where)};
}

const std::string pointer = "version https://git-lfs.github.com/spec/v1\noid sha256:0\nsize 1\n";

std::vector<row> rows()
{
    using enum meios::diagnostic_code;
    const std::string link = "<link name=\"a\"/>";
    std::vector<row> all{
            with("an undefined property in an included file", include("part.xacro"), {{"arm/urdf/part.xacro", robot("\n\n<link name=\"${nothing}\"/>")}}, undefined_property,
                 "arm/urdf/part.xacro:3"),
            with("a missing include", link + include("$(find arm)/urdf/none.xacro"), {}, unresolved_include, "arm/urdf/arm.xacro:2"),
            with("a missing relative include", link + include("../none.xacro"), {}, unresolved_include, "arm/urdf/arm.xacro:2"),
            with("an include cycle", include("part.xacro"), {{"arm/urdf/part.xacro", robot('\n' + include("arm.xacro"))}}, xacro_structural_error, "arm/urdf/part.xacro:2"),
            with("a pattern matching nothing", link + include("$(find arm)/parts/*.xacro"), {}, unmatched_include_glob, "arm/urdf/arm.xacro:2"),
            with("a missing mesh", link_of("a", mesh("$(find arm)/meshes/none.stl")), {}, unresolved_asset, "arm/urdf/arm.xacro:"),
            with("a missing mesh beside its file", include("parts/part.xacro"), {{"arm/urdf/parts/part.xacro", robot(link_of("a", mesh("none.stl")))}}, unresolved_asset,
                 "arm/urdf/arm.xacro:"),
            with("a mesh out of the tree", link_of("a", mesh("$(find arm)/../../../none.stl")), {}, unresolved_asset, "arm/urdf/arm.xacro:"),
            with("a pointer file for a mesh", link_of("a", mesh("../meshes/link.stl")), {{"arm/meshes/link.stl", pointer}}, lfs_pointer_asset, "arm/urdf/arm.xacro:"),
            with("a malformed include", include("part.xacro"), {{"arm/urdf/part.xacro", "<robot>\n<link\n</robot>"}}, xacro_parse_error, "arm/urdf/part.xacro:"),
    };
    all.push_back({"a wrong number",
                   {{"arm/urdf/arm.xacro", "<robot name=\"r\">\n<link name=\"a\"><inertial><mass value=\"heavy\"/></inertial></link></robot>"}},
                   invalid_number,
                   "arm/urdf/arm.xacro:2"});
    all.push_back({"a malformed document", {{"arm/urdf/arm.xacro", "<robot>\n<link\n</robot>"}}, xml_parse_error, "arm/urdf/arm.xacro:"});
#ifdef MEIOS_HAS_YAML
    all.push_back(with("a syntax error in YAML", "<link name=\"${xacro.load_yaml('$(find arm)/config/a.yaml')['a']}\"/>", {{"arm/config/a.yaml", "a: 1\nb: [1, 2\n"}}, expression_error,
                       "arm/urdf/arm.xacro:2"));
    all.push_back(with("a missing YAML file", "<link name=\"${xacro.load_yaml('$(find arm)/config/none.yaml')['a']}\"/>", {}, unresolved_asset, ""));
#endif
    return all;
}

meios::zip_source by_bytes(const std::string &archive, meios::log_sink &log)
{
    return {meios::zip_input::bytes(archive, "robot.zip"), meios::zip_layout::by_folder(), log};
}

std::string at_path(const include_tree::tree &held)
{
    return (held.root() / "robot.zip").generic_string() + "!/";
}

// A document that cannot be read as XML is reported by the returned error alone.
asset_places_fixture::noted first_of(const attempt &made)
{
    if(!made.records.empty())
        return made.records.front();
    REQUIRE_FALSE(made.loaded.has_value());
    const meios::load_error &error = made.loaded.error();
    return {meios::level::error, error.code, error.message, error.loc, error.cause};
}

void names_the_entry(const attempt &made, const std::string &shown, const row &each)
{
    zip_source_sweep::clean(made);
    const asset_places_fixture::noted first = first_of(made);
    INFO(meios::to_string(first.code) << " at " << meios::to_string(first.loc) << ": " << first.message);
    CHECK(first.code == each.code);
    const std::string named = each.where.empty() ? first.message : zip_source_sweep::located(first.loc);
    CHECK(named.find(shown + each.where) != std::string::npos);
}

void same_but_for_the_prefix(const attempt &zipped, const std::string &shown, const attempt &plain, const std::filesystem::path &directory)
{
    using zip_source_sweep::told;
    CHECK(told(zipped.records, {shown}) == told(plain.records, zip_source_sweep::spellings(directory)));
}

attempt from_directory(const include_tree::tree &held, const row &each)
{
    for(const entry &one : each.entries)
        held.write("ws/" + one.name, one.bytes);
    layered stack;
    return stack.directory(held.root() / "ws").load(document);
}

}

TEST_CASE("each record of a load from a zip names the archive, the entry and the line", "[io][zip][display]")
{
    for(const row &each : rows())
    {
        CAPTURE(each.defect);
        const include_tree::tree held;
        const std::string archive = archived(each.entries);
        const attempt plain       = from_directory(held, each);

        layered by_path;
        by_path.source(zip_source_fixture::opened_at(held.write("robot.zip", archive), by_path.log()));
        const attempt at_file = by_path.load(document);
        names_the_entry(at_file, at_path(held), each);
        same_but_for_the_prefix(at_file, at_path(held), plain, held.root() / "ws");

        layered in_memory;
        in_memory.source(by_bytes(archive, in_memory.log()));
        const attempt at_name = in_memory.load(document);
        names_the_entry(at_name, "robot.zip!/", each);
        same_but_for_the_prefix(at_name, "robot.zip!/", plain, held.root() / "ws");
    }
}

TEST_CASE("the shown entry is its whole name in the archive, below an inner folder and for a package named by the caller", "[io][zip][display]")
{
    const std::string archive = archived({{"ws/arm/urdf/arm.xacro", robot(include("$(find limb)/urdf/none.xacro"))}});
    const include_tree::tree held;
    layered stack;
    stack.source(zip_source_fixture::opened(held, archive, meios::zip_layout::one_package("limb", "ws/arm"), stack.log()));
    const attempt made = stack.load(meios::served_reference{"limb", "urdf/arm.xacro"});
    zip_source_sweep::clean(made);
    REQUIRE_FALSE(made.loaded.has_value());
    CHECK(made.loaded.error().loc.file.generic_string() == at_path(held) + "ws/arm/urdf/arm.xacro");
    CHECK(made.loaded.error().message.find('"' + at_path(held) + "ws/arm/urdf/none.xacro\"") != std::string::npos);
}
