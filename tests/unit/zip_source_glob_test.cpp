#include "zip_source_sweep.h"
#include "xacro_include_tree.h"
#include "zip_source_fixture.h"
#include "load_asset_places_fixture.h"
#include "load_served_document_fixture.h"

#include <meios/urdf.h>

#include <meios/source_zip/zip_errc.h>
#include <meios/source_zip/zip_options.h>

#include <meios/io/served_reference.h>

#include <meios/diagnostic/topology_policy.h>
#include <meios/diagnostic/diagnostic_code.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <algorithm>
#include <filesystem>

using include_tree::robot;
using include_tree::include;
using zip_source_fixture::entry;
using zip_source_fixture::flipped;
using zip_source_fixture::archived;
using zip_source_fixture::opened_at;
using zip_source_fixture::accepting_damage;
using asset_places_fixture::noted;
using asset_places_fixture::attempt;
using served_document_fixture::layered;

namespace
{

const meios::served_reference document{"arm", "urdf/arm.xacro"};

entry part(const std::string &name, const std::string &link)
{
    return {name, robot("<link name=\"" + link + "\"/>")};
}

std::vector<entry> holding(const std::string &body)
{
    return {{"arm/urdf/arm.xacro", robot(body + "<link name=\"own\"/>")},
            part("arm/urdf/parts/b.xacro", "b"),
            part("arm/urdf/parts/a.xacro", "a"),
            part("arm/urdf/parts/C.xacro", "upper"),
            part("arm/urdf/parts/.dot.xacro", "dot"),
            part("arm/urdf/parts/a[1].xacro", "bracketed"),
            {"arm/urdf/parts/notes.txt", "no part"},
            {"arm/urdf/partsfile", "no folder"},
            part("arm/urdf/d1/part.xacro", "one"),
            part("arm/urdf/d10/part.xacro", "ten"),
            part("arm/urdf/d2/part.xacro", "two"),
            {"arm/urdf/d3/other.xacro", robot("")},
            part("hand/urdf/palm.xacro", "palm"),
            part("hand/urdf/thumb.xacro", "thumb"),
            part("foot/urdf/sole.xacro", "sole")};
}

const std::vector<std::string> patterns{"parts/*.xacro",
                                        "$(find arm)/urdf/parts/*.xacro",
                                        "parts/[ab].xacro",
                                        "parts/a[1].xacro",
                                        "parts/.*.xacro",
                                        "parts*/a.xacro",
                                        "*/part.xacro",
                                        "$(find arm)/urdf/*/part.xacro",
                                        "$(find arm)/urdf/d?/*",
                                        "./p?rts/../parts/a.*",
                                        "../../hand/urdf/*.xacro",
                                        "../../h*/urdf/*.xacro",
                                        "$(find arm)/../[fh]*/*/*.xacro",
                                        "$(find arm)/../*/urdf/sole.xacro",
                                        "parts/*.urdf",
                                        "missing/*.xacro",
                                        "partsfile/*"};

std::vector<std::string> links(const attempt &made)
{
    if(!made.loaded)
        return {"refused: " + made.loaded.error().message};
    std::vector<std::string> names;
    for(const meios::link<> &one : made.loaded->robot.links)
        names.push_back(one.name);
    return names;
}

meios::urdf_load_options several_roots()
{
    meios::urdf_load_options opts;
    opts.topology = meios::topology_policy::warn;
    return opts;
}

attempt from_directory(const include_tree::tree &held, const std::string &body)
{
    for(const entry &one : holding(body))
        held.write("ws/" + one.name, one.bytes);
    layered stack;
    return stack.directory(held.root() / "ws").load(document, several_roots());
}

attempt from_zip(const include_tree::tree &held, const std::string &archive, const meios::zip_options &options = {})
{
    layered stack;
    return stack.source(opened_at(held.write("robot.zip", archive), stack.log(), options)).load(document, several_roots());
}

void refuses_naming(const attempt &made, meios::zip_errc error, const std::string &shown)
{
    zip_source_sweep::clean(made);
    REQUIRE_FALSE(made.loaded.has_value());
    CHECK(zip_source_fixture::blames(made, error));
    INFO(made.loaded.error().message);
    CHECK(std::ranges::any_of(made.records, [&shown](const noted &each) { return each.message.find(shown) != std::string::npos; }));
}

}

TEST_CASE("a pattern in a zip includes what it includes in the directory it was zipped from, in the same order", "[io][zip][glob]")
{
    std::size_t matching = 0;
    for(const std::string &pattern : patterns)
    {
        CAPTURE(pattern);
        const include_tree::tree held;
        const attempt plain  = from_directory(held, include(pattern));
        const attempt zipped = from_zip(held, archived(holding(include(pattern))));
        zip_source_sweep::clean(zipped);
        CHECK(links(zipped) == links(plain));
        const auto unmatched = [](const attempt &made) { return std::ranges::count(made.records, meios::diagnostic_code::unmatched_include_glob, &noted::code); };
        CHECK(unmatched(zipped) == unmatched(plain));
        if(unmatched(plain) == 0)
            ++matching;
    }
    CHECK(matching == patterns.size() - 3);
}

TEST_CASE("a folder written in another case matches nothing in a zip, on a disk that folds case too", "[io][zip][glob]")
{
    for(const std::string pattern : {"PARTS/*.xacro", "$(find arm)/urdf/Parts/*.xacro", "[P]arts/*.xacro"})
    {
        CAPTURE(pattern);
        const include_tree::tree held;
        CHECK(links(from_zip(held, archived(holding(include(pattern))))) == std::vector<std::string>{"own"});
    }
}

TEST_CASE("a pattern matching a damaged entry refuses the load in both modes and includes no other match", "[io][zip][glob]")
{
    for(const std::string pattern : {"parts/*.xacro", "$(find arm)/urdf/parts/*.xacro", "p*/b.*", "../../a*/urdf/parts/?.xacro"})
        for(const std::string &body : {include(pattern), "<xacro:include filename=\"" + pattern + "\" optional=\"true\"/>"})
        {
            CAPTURE(body);
            const include_tree::tree held;
            const std::string archive = flipped(archived(holding(body)), "arm/urdf/parts/b.xacro");
            refuses_naming(from_zip(held, archive), meios::zip_errc::damaged_package, "robot.zip!/arm/urdf/parts/b.xacro");
            refuses_naming(from_zip(held, archive, accepting_damage()), meios::zip_errc::damaged_entry, "robot.zip!/arm/urdf/parts/b.xacro");
        }
}

TEST_CASE("a pattern matching none of the damaged entries includes its matches in the lenient mode", "[io][zip][glob]")
{
    const include_tree::tree held;
    const std::string body = include("parts/a.*");
    CHECK(links(from_zip(held, flipped(archived(holding(body)), "arm/urdf/parts/b.xacro"), accepting_damage())) == std::vector<std::string>{"a", "own"});
}

TEST_CASE("a pattern entering a damaged package nothing unpacked yet refuses the load", "[io][zip][glob]")
{
    const include_tree::tree held;
    const std::string body = include("../../h*/urdf/*.xacro");
    refuses_naming(from_zip(held, flipped(archived(holding(body)), "hand/urdf/thumb.xacro")), meios::zip_errc::damaged_package, "robot.zip!/hand/urdf/thumb.xacro");
}
