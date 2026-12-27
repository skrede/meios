#include "xacro_include_tree.h"
#include "unpacked_layer_fixture.h"
#include "load_asset_places_fixture.h"

#include <meios/io/source_stack.h>
#include <meios/io/directory_source.h>
#include <meios/io/unpacked_display.h>

#include <meios/diagnostic/level.h>
#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/diagnostic_code.h>
#include <meios/diagnostic/source_location.h>
#include <meios/diagnostic/operation_failure.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <filesystem>
#include <string_view>

using unpacked_layer_fixture::shelf;
using asset_places_fixture::noted;

namespace
{

// A stack over one unpacked tree. The fixture's tree shows `crate!/` and the path below it.
struct unpacked
{
    unpacked()
            : held()
            , sources(unpacked_layer_fixture::layer(held, {{"arm/meshes/x.stl", "x", shelf::listed}, {"arm_left/meshes/x.stl", "x", shelf::listed}}))
            , root(unpacked_layer_fixture::unpacked_root(held).generic_string())
            , names(sources)
    {
    }

    include_tree::tree held;
    meios::source_stack sources;
    std::string root;
    meios::detail::shown_names names;
};

// Every `/` spelled the way a Windows message or its escaped form would.
std::string respelled(std::string_view path, std::string_view separator)
{
    std::string out;
    for(const char each : path)
        out += each == '/' ? std::string(separator) : std::string(1, each);
    return out;
}

std::vector<noted> heard_through(const unpacked &tree, const std::string &path)
{
    std::vector<noted> records;
    meios::log_sink_f inner{asset_places_fixture::recorder{records}};
    meios::detail::showing_log_sink log(tree.sources, inner);
    const meios::source_location at{path, 3, 7};
    log.log(meios::level::info, "in '" + path + '\'');
    log.log(meios::level::warn, at, "in '" + path + '\'');
    log.log(meios::level::error, meios::diagnostic_code::cannot_open, at, "in '" + path + '\'');
    log.log(meios::level::error, meios::diagnostic_code::cannot_open, at, {meios::operation_kind::open, {5, refused_layer_fixture::category}}, "in '" + path + '\'');
    return records;
}

}

TEST_CASE("a path below an unpacked tree is shown by its entry, and any other as it is", "[io][unpacked]")
{
    const unpacked tree;
    const auto shown = [&tree](const std::string &path) { return tree.names.path(path).generic_string(); };
    CHECK_FALSE(tree.names.empty());
    CHECK(shown(tree.root + "/arm/meshes/x.stl") == "crate!/arm/meshes/x.stl");
    CHECK(shown(tree.root + "/arm/urdf/../missing.stl") == "crate!/arm/missing.stl");
    CHECK(shown(tree.root + "/arm") == "crate!/arm");
    CHECK(shown(tree.root) == "crate!/");
    for(const std::string &other :
        {tree.root + "_beside/arm/x.stl", tree.root + "/../.meios-staging/arm/x.stl", std::string("/tmp/other/arm/x.stl"), std::string("arm/x.stl"), std::string()})
        CHECK(tree.names.path(other) == std::filesystem::path(other));
    CHECK_FALSE(std::filesystem::exists(tree.root + "/arm"));
}

TEST_CASE("each unpacked path in a text is shown by its entry and the rest is left as written", "[io][unpacked]")
{
    const unpacked tree;
    const std::string &root = tree.root;
    CHECK(tree.names.text("from " + root + "/arm/a.stl, then " + root + "/arm_left/b.stl") == "from crate!/arm/a.stl, then crate!/arm_left/b.stl");
    CHECK(tree.names.text("'" + root + "/arm/a.stl:" + root + "/arm_left/b.stl'") == "'crate!/arm/a.stl:crate!/arm_left/b.stl'");
    CHECK(tree.names.text("in '" + root + "/arm/../arm_left/x.stl'") == "in 'crate!/arm_left/x.stl'");
    CHECK(tree.names.text("in '" + root + "/arm/../../x.stl'") == "in 'crate!/arm/../../x.stl'");
    CHECK(tree.names.text("in '" + root + "/arm/'") == "in 'crate!/arm/'");
    CHECK(tree.names.text("in '" + root + "'") == "in 'crate!/'");
    CHECK(tree.names.text("in " + root + ": gone") == "in crate!/: gone");
    for(const std::string &other : {"in '" + root + "_beside/arm/x.stl'", std::string(R"(C:\arm\x.stl and "\d+" of '/tmp/arm')"), std::string()})
        CHECK(tree.names.text(other) == other);
    CHECK_FALSE(std::filesystem::exists(root + "/arm"));
}

TEST_CASE("a path spelled with any separator comes out with the one an entry has", "[io][unpacked]")
{
    const unpacked tree;
    const std::string path = tree.root + "/arm/meshes/x.stl";
    for(const std::string &spelling : {path, respelled(path, "\\"), respelled(path, "\\\\"), respelled(tree.root, "\\") + "/arm\\meshes\\\\x.stl"})
    {
        CAPTURE(spelling);
        const std::string shown = "crate!/arm/meshes/x.stl";
        CHECK(tree.names.text("in '" + spelling + "' of \\d") == "in '" + shown + "' of \\d");
        CHECK(tree.names.text("in \"" + spelling + "\" of \\d") == "in \"" + shown + "\" of \\d");
        CHECK(tree.names.text("at 'file://" + spelling + "' or \\") == "at 'file://" + shown + "' or \\");
        CHECK(tree.names.text("cannot open " + spelling + ": a \\ b") == "cannot open " + shown + ": a \\ b");
        CHECK(tree.names.text("cannot open " + spelling) == "cannot open " + shown);
    }
}

TEST_CASE("a record reaches the sink on the overload it was sent on, with its cause and its place shown", "[io][unpacked]")
{
    const unpacked tree;
    const std::vector<noted> records = heard_through(tree, tree.root + "/arm/urdf/a.urdf");
    REQUIRE(records.size() == 4);
    for(const noted &each : records)
        CHECK(each.message == "in 'crate!/arm/urdf/a.urdf'");
    CHECK(records[0].loc.file.empty());
    CHECK(records[1].code == meios::diagnostic_code::unspecified);
    for(std::size_t at = 1; at < records.size(); ++at)
        CHECK(meios::to_string(records[at].loc) == "crate!/arm/urdf/a.urdf:3:7");
    CHECK(records[2].code == meios::diagnostic_code::cannot_open);
    CHECK_FALSE(records[2].cause.has_value());
    REQUIRE(records[3].cause.has_value());
    CHECK(records[3].cause->operation == meios::operation_kind::open);
}

TEST_CASE("a stack with no unpacked layer shows everything as it is", "[io][unpacked]")
{
    const include_tree::tree held;
    meios::log_sink silent;
    const meios::source_stack sources{meios::directory_source(held.root(), silent)};
    const meios::detail::shown_names names(sources);
    const std::string path = (held.root() / "arm" / "x.stl").string();
    CHECK(names.empty());
    CHECK(names.path(path) == std::filesystem::path(path));
    CHECK(names.text("in '" + path + "' of \\d") == "in '" + path + "' of \\d");
}
