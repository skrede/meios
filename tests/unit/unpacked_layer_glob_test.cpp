#include "meios/xacro/glob_walk.h"
#include "meios/xacro/glob_listing.h"

#include "xacro_include_tree.h"
#include "unpacked_layer_fixture.h"
#include "load_asset_places_fixture.h"
#include "load_served_document_fixture.h"

#include <meios/urdf.h>

#include <meios/io/served_reference.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstdint>
#include <optional>
#include <algorithm>
#include <filesystem>
#include <functional>
#include <string_view>

using unpacked_layer_fixture::entry;
using unpacked_layer_fixture::layer;
using unpacked_layer_fixture::shelf;
using asset_places_fixture::attempt;
using served_document_fixture::layered;

namespace
{

using matches = std::optional<std::vector<std::string>>;

entry part(const std::string &rest, shelf at = shelf::listed)
{
    return {rest, include_tree::robot("<link name=\"" + std::filesystem::path(rest).stem().string() + "\"/>"), at};
}

std::vector<entry> holding(const std::string &body)
{
    return {{"p/urdf/robot.xacro", include_tree::robot(body), shelf::listed},
            part("p/urdf/parts/two.xacro"),
            part("p/urdf/parts/one.xacro"),
            part("p/urdf/parts/hidden.xacro", shelf::hidden),
            part("p/urdf/PARTS/folded.xacro", shelf::hidden),
            part("t/urdf/other.xacro")};
}

attempt load_part(const include_tree::tree &held, const std::string &filename, const std::vector<std::string> &torn = {})
{
    layered stack;
    stack.source(layer(held, holding(include_tree::include(filename) + "<link name=\"own\"/>"), torn));
    meios::urdf_load_options opts;
    opts.topology = meios::topology_policy::warn;
    return stack.load(meios::served_reference{"p", "urdf/robot.xacro"}, opts);
}

std::vector<std::string> links(const attempt &made)
{
    if(!made.loaded)
        return {"refused: " + made.loaded.error().message};
    std::vector<std::string> names;
    for(const meios::link<> &one : made.loaded->robot.links)
        names.push_back(one.name);
    return names;
}

// Beside the tree stands a folder it does not hold.
struct listed_part
{
    listed_part()
            : held()
            , layer(unpacked_layer_fixture::layer(held, holding("")))
            , base(layer.tree->root() / "p" / "urdf")
    {
        held.write("beside/x.xacro", "<robot/>");
        REQUIRE(layer.tree->at("p/urdf").has_value());
    }

    matches walk(std::string_view pattern, const std::function<bool()> &charge) const
    {
        return meios::detail::glob_walk(meios::detail::glob_listing(base, {*layer.tree}), pattern, charge);
    }

    include_tree::tree held;
    unpacked_layer_fixture::indexed_layer layer;
    std::filesystem::path base;
};

}

TEST_CASE("a pattern below an unpacked package matches what the index holds and nothing else", "[xacro][include][glob][source]")
{
    using names = std::vector<std::string>;
    for(const std::string way : {"", "$(find p)/urdf/", "../urdf/"})
    {
        CAPTURE(way);
        const include_tree::tree held;
        CHECK(links(load_part(held, way + "parts/*.xacro")) == names{"one", "two", "own"});
        CHECK(links(load_part(held, way + "p*/*.xacro")) == names{"one", "two", "own"});
        CHECK(links(load_part(held, way + "PARTS/*.xacro")) == names{"own"});
        CHECK(links(load_part(held, way + "[P]arts/*.xacro")) == names{"own"});
        CHECK(links(load_part(held, way + "P*/*.xacro")) == names{"own"});
        CHECK(links(load_part(held, way + "parts/[O]ne.xacro")) == names{"own"});
        CHECK(links(load_part(held, way + "*/hidden.xacro")) == names{"own"});
        CHECK(links(load_part(held, way + "../../t*/urdf/*.xacro")) == names{"other", "own"});
    }
}

TEST_CASE("a match that could not be unpacked refuses the pattern in the layer's words", "[xacro][include][glob][source]")
{
    for(const std::string pattern : {"parts/*.xacro", "$(find p)/urdf/p*/one.xacro"})
    {
        CAPTURE(pattern);
        const include_tree::tree held;
        const attempt made = load_part(held, pattern, {"p/urdf/parts/one.xacro"});
        CHECK_FALSE(made.loaded.has_value());
        CHECK(std::ranges::any_of(made.records, [](const asset_places_fixture::noted &each) { return each.message.find("the crate is torn") != std::string::npos; }));
    }
}

TEST_CASE("a walk below a tree is charged once for each name the index lists", "[xacro][glob][source]")
{
    const listed_part made;
    int32_t calls       = 0;
    const auto counting = [&calls] { return ++calls < 5; };
    CHECK(made.walk("parts/*.xacro", counting) == matches{{"parts/one.xacro", "parts/two.xacro"}});
    CHECK(calls == 2);
    calls = 0;
    CHECK(made.walk("*/*", counting) == matches{{"parts/one.xacro", "parts/two.xacro"}});
    CHECK(calls == 4);
    calls = 3;
    CHECK(made.walk("*/*", counting) == std::nullopt);
    CHECK(calls == 5);
}

TEST_CASE("a pattern matches without case on a disk that folds it and by exact case in a tree", "[xacro][glob][source]")
{
    using names = std::vector<std::string>;
    const listed_part made;
    const auto free = [] { return true; };
    const std::filesystem::path outside = made.base.parent_path().parent_path().parent_path();
    const meios::detail::glob_listing folding(outside, {*made.layer.tree}, meios::detail::glob_case::folded);
    CHECK(meios::detail::glob_walk(folding, "[B]ESIDE/X.*", free) == matches{names{"beside/x.xacro"}});
    CHECK(meios::detail::glob_walk(folding, "UNP*/p/urdf/[p]arts/t*", free) == matches{names{"unpacked/p/urdf/parts/two.xacro"}});
    for(const std::string_view other : {"UNP*/p/urdf/[P]arts/*", "UNP*/p/urdf/P*/*", "UNP*/p/urdf/[p]arts/T*", "UNP*/[P]/urdf/*"})
    {
        CAPTURE(other);
        CHECK(meios::detail::glob_walk(folding, other, free) == matches{names{}});
    }
}

TEST_CASE("a walk leaving the tree or entering it asks the disk outside and the index inside", "[xacro][glob][source]")
{
    const listed_part made;
    const auto free = [] { return true; };
    CHECK(made.walk("../../../beside/*", free) == matches{{"../../../beside/x.xacro"}});
    const std::filesystem::path outside = made.base.parent_path().parent_path().parent_path();
    const meios::detail::glob_listing from_outside(outside, {*made.layer.tree});
    CHECK(meios::detail::glob_walk(from_outside, "unp*/p/urdf/PARTS/*", free) == matches{std::vector<std::string>{}});
    CHECK(meios::detail::glob_walk(from_outside, "unpacked/?/*/parts/t*", free) == matches{{"unpacked/p/urdf/parts/two.xacro"}});
    CHECK(made.walk("", free) == matches{std::vector<std::string>{}});
}
