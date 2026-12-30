#include "xacro_include_tree.h"
#include "load_beside_root_fixture.h"

#include <meios/urdf.h>

#include <meios/io/source_stack.h>
#include <meios/io/memory_source.h>
#include <meios/io/directory_source.h>

#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/diagnostic_code.h>
#include <meios/diagnostic/capturing_log_sink.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <utility>
#include <filesystem>
#include <system_error>

using beside_root_fixture::load_outcome;

namespace
{

const std::string manifest_text = "<package format=\"3\"><name>p</name></package>";
const std::string required_text = include_tree::reads_leaf("$(find p)/part.xacro");
const std::string optional_text = include_tree::robot("<xacro:include filename=\"$(find p)/part.xacro\" optional=\"true\"/><link name=\"kept\"/>");

bool linked_out(const include_tree::tree &held, bool holds_file)
{
    std::filesystem::create_directories(held.root() / "outside" / "p");
    std::filesystem::create_directories(held.root() / "r1");
    if(holds_file)
        held.write("outside/p/part.xacro", include_tree::binds("outside"));
    std::error_code error;
    std::filesystem::create_directory_symlink(held.root() / "outside" / "p", held.root() / "r1" / "p", error);
    return !error;
}

void lower_package(const include_tree::tree &held, bool holds_file)
{
    held.write("r2/p/package.xml", manifest_text);
    if(holds_file)
        held.write("r2/p/part.xacro", include_tree::binds("lower"));
}

load_outcome loaded(const include_tree::tree &held, const std::filesystem::path &document)
{
    meios::log_sink silent;
    meios::capturing_log_sink log{silent};
    meios::source_stack sources{meios::directory_source{held.root() / "r1", log}, meios::directory_source{held.root() / "r2", log}};
    return meios::load_urdf(document, meios::urdf_load_options{}, sources, log);
}

include_tree::expansion_result expanded(const include_tree::tree &held, const std::filesystem::path &document)
{
    meios::log_sink log;
    meios::source_stack sources{meios::directory_source{held.root() / "r1", log}, meios::directory_source{held.root() / "r2", log}};
    return include_tree::expand_file(document, sources, log);
}

// A refusal renders and loads nothing, so neither the linked-out copy nor a lower layer's copy was read.
// Filenames are compared, since a temporary directory may be reached through a link.
template<typename Outcome>
bool refused_at(const Outcome &out, const std::filesystem::path &document)
{
    if(out.has_value())
        return false;
    UNSCOPED_INFO(out.error().message);
    return out.error().code == meios::diagnostic_code::uncontained_asset && out.error().loc.line == 1 && out.error().loc.file.filename() == document.filename();
}

}

TEST_CASE("a find-led include whose only layer finds its package directory linked out of every root refuses as uncontained at its line, optional or not",
          "[urdf][xacro][include][load][containment][layer][link][find_led]")
{
    const include_tree::tree held;
    if(!linked_out(held, true))
        SKIP("this host cannot create a symlink");

    meios::log_sink silent;
    meios::capturing_log_sink log{silent};
    meios::source_stack sources{meios::directory_source{held.root() / "r1", log}};
    for(const std::filesystem::path &document : {held.write("doc/required.xacro", required_text), held.write("doc/optional.xacro", optional_text)})
    {
        CHECK(refused_at(include_tree::expand_file(document, sources, log), document));
        CHECK(refused_at(meios::load_urdf(document, meios::urdf_load_options{}, sources, log), document));
    }
}

TEST_CASE("a find-led include whose higher layer finds its package directory linked out of every root refuses as uncontained at its line, and no lower layer's copy is read",
          "[urdf][xacro][include][load][containment][layer][link][find_led]")
{
    const include_tree::tree held;
    if(!linked_out(held, true))
        SKIP("this host cannot create a symlink");
    lower_package(held, true);
    const std::filesystem::path document = held.write("doc/required.xacro", required_text);

    CHECK(refused_at(expanded(held, document), document));
    CHECK(refused_at(loaded(held, document), document));
}

TEST_CASE("an optional find-led include whose higher layer finds its package directory linked out of every root refuses as uncontained at its line, though a lower layer "
          "holds the package",
          "[urdf][xacro][include][load][containment][layer][link][find_led]")
{
    for(const bool lower_holds_file : {false, true})
    {
        const include_tree::tree held;
        if(!linked_out(held, true))
            SKIP("this host cannot create a symlink");
        lower_package(held, lower_holds_file);
        const std::filesystem::path document = held.write("doc/optional.xacro", optional_text);

        CHECK(refused_at(loaded(held, document), document));
    }
}

TEST_CASE("a find-led include whose higher layer's package directory links out of every root to nothing refuses as uncontained at its line, though a lower layer holds "
          "the file",
          "[urdf][xacro][include][load][containment][layer][link][find_led]")
{
    const include_tree::tree held;
    if(!linked_out(held, false))
        SKIP("this host cannot create a symlink");
    lower_package(held, true);

    for(const std::filesystem::path &document : {held.write("doc/required.xacro", required_text), held.write("doc/optional.xacro", optional_text)})
        CHECK(refused_at(loaded(held, document), document));
}

TEST_CASE("a find-led include a byte layer ranked above the refusing layer holds reads the byte layer's file", "[urdf][xacro][include][containment][layer][memory][link][find_led]")
{
    const include_tree::tree held;
    if(!linked_out(held, true))
        SKIP("this host cannot create a symlink");
    const std::filesystem::path document = held.write("doc/find.xacro", required_text);
    meios::log_sink log;
    meios::memory_source above{log};
    above.add("p", "part.xacro", include_tree::binds("mem"));
    meios::source_stack sources{std::move(above), meios::directory_source{held.root() / "r1", log}};

    CHECK(include_tree::renders_link(include_tree::expand_file(document, sources, log), "mem"));
}
