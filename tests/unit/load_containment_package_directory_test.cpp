#include "xacro_include_tree.h"
#include "load_beside_root_fixture.h"

#include <meios/urdf.h>

#include <meios/io/source_stack.h>
#include <meios/io/source_handle.h>
#include <meios/io/source_lookup.h>
#include <meios/io/package_source.h>
#include <meios/io/resolved_asset.h>
#include <meios/io/directory_source.h>

#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/diagnostic_code.h>
#include <meios/diagnostic/operation_failure.h>
#include <meios/diagnostic/capturing_log_sink.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <optional>
#include <filesystem>
#include <string_view>
#include <system_error>

using beside_root_fixture::loads_link;
using beside_root_fixture::load_outcome;

namespace
{

const std::string required_text = include_tree::reads_leaf("package://p/part.xacro");
const std::string optional_text = include_tree::robot("<xacro:include filename=\"package://p/part.xacro\" optional=\"true\"/><link name=\"kept\"/>");

// The higher layer's package directory links to one outside every root that holds the file and no package.xml.
bool linked_package(const include_tree::tree &held, bool lower)
{
    held.write("outside/p/part.xacro", include_tree::binds("outside"));
    std::filesystem::create_directories(held.root() / "r1");
    if(lower)
        held.write("r2/p/package.xml", "<package format=\"3\"><name>p</name></package>");
    std::error_code error;
    std::filesystem::create_directory_symlink(held.root() / "outside" / "p", held.root() / "r1" / "p", error);
    return !error;
}

meios::source_stack stack_of(const include_tree::tree &held, bool lower, meios::log_sink &log)
{
    meios::source_stack sources{meios::directory_source{held.root() / "r1", log}};
    if(lower)
        sources.push_back(meios::source_handle(meios::directory_source{held.root() / "r2", log}));
    return sources;
}

include_tree::expansion_result expanded(const include_tree::tree &held, bool lower, const std::string &text, const std::filesystem::path &document)
{
    meios::log_sink log;
    meios::source_stack sources = stack_of(held, lower, log);
    return include_tree::expand_text(text, document, sources, log);
}

load_outcome loaded(const include_tree::tree &held, bool lower, const std::filesystem::path &document)
{
    meios::log_sink silent;
    meios::capturing_log_sink log{silent};
    meios::source_stack sources = stack_of(held, lower, log);
    return meios::load_urdf(document, meios::urdf_load_options{}, sources, log);
}

template<typename Outcome>
bool refused_at(const Outcome &out, const std::filesystem::path &document)
{
    if(out.has_value())
        return false;
    UNSCOPED_INFO(out.error().message);
    return out.error().code == meios::diagnostic_code::uncontained_asset && out.error().loc.line == 1 && out.error().loc.file.filename() == document.filename();
}

void expand_refuses(const include_tree::tree &held, bool lower, const std::string &text, const std::string &at)
{
    const std::filesystem::path document     = held.write(at, text);
    const include_tree::expansion_result out = expanded(held, lower, text, document);
    CHECK_FALSE(include_tree::renders_link(out, "outside"));
    CHECK(refused_at(out, document));
}

void load_refuses(const include_tree::tree &held, bool lower, const std::string &text, const std::string &at)
{
    const std::filesystem::path document = held.write(at, text);
    const load_outcome out               = loaded(held, lower, document);
    CHECK_FALSE(loads_link(out, "outside"));
    CHECK(refused_at(out, document));
}

// Refuses every file of the package p as outside the directories it admits, as a caller's own source may.
class refusing_layer
{
public:
    static meios::capability_descriptor capabilities()
    {
        return {meios::source_kind::directory, false};
    }

    std::optional<meios::resolved_asset> locate(std::string_view, std::string_view) const
    {
        return std::nullopt;
    }

    meios::source_lookup_result try_locate(std::string_view package, std::string_view) const
    {
        if(package != "p")
            return std::optional<meios::resolved_asset>{};
        return meios::unexpected<meios::operation_failure>({meios::operation_kind::contain, std::make_error_code(std::errc::permission_denied)});
    }
};

}

TEST_CASE("a package include whose only layer finds its package directory linked out of every root refuses as uncontained at its line through expand, optional or not",
          "[urdf][xacro][include][load][containment][layer][link][optional]")
{
    const include_tree::tree held;
    if(!linked_package(held, false))
        SKIP("this host cannot create a symlink");
    expand_refuses(held, false, required_text, "doc/top.xacro");
    expand_refuses(held, false, optional_text, "doc/optional.xacro");
}

TEST_CASE("a package include whose only layer finds its package directory linked out of every root refuses as uncontained at its line through load, optional or not",
          "[urdf][xacro][include][load][containment][layer][link][optional]")
{
    const include_tree::tree held;
    if(!linked_package(held, false))
        SKIP("this host cannot create a symlink");
    load_refuses(held, false, required_text, "doc/top.xacro");
    load_refuses(held, false, optional_text, "doc/optional.xacro");
}

TEST_CASE("a package include whose higher layer finds its package directory linked out of every root refuses as uncontained at its line through expand, though a lower "
          "layer holds the package without the file",
          "[urdf][xacro][include][load][containment][layer][link]")
{
    const include_tree::tree held;
    if(!linked_package(held, true))
        SKIP("this host cannot create a symlink");
    expand_refuses(held, true, required_text, "doc/top.xacro");
}

TEST_CASE("a package include whose higher layer finds its package directory linked out of every root refuses as uncontained at its line through load, though a lower "
          "layer holds the package without the file",
          "[urdf][xacro][include][load][containment][layer][link]")
{
    const include_tree::tree held;
    if(!linked_package(held, true))
        SKIP("this host cannot create a symlink");
    load_refuses(held, true, required_text, "doc/top.xacro");
}

TEST_CASE("an optional package include whose higher layer finds its package directory linked out of every root refuses as uncontained at its line through expand, "
          "though a lower layer holds the package without the file",
          "[urdf][xacro][include][load][containment][layer][link][optional]")
{
    const include_tree::tree held;
    if(!linked_package(held, true))
        SKIP("this host cannot create a symlink");
    expand_refuses(held, true, optional_text, "doc/top.xacro");
}

TEST_CASE("an optional package include whose higher layer finds its package directory linked out of every root refuses as uncontained at its line through load, "
          "though a lower layer holds the package without the file",
          "[urdf][xacro][include][load][containment][layer][link][optional]")
{
    const include_tree::tree held;
    if(!linked_package(held, true))
        SKIP("this host cannot create a symlink");
    load_refuses(held, true, optional_text, "doc/top.xacro");
}

TEST_CASE("a package include a caller's own layer refuses as uncontained refuses at its line, though no other layer holds the package", "[urdf][xacro][include][containment][layer]")
{
    const include_tree::tree held;
    const std::filesystem::path document = held.write("doc/top.xacro", required_text);
    meios::log_sink log;
    meios::source_stack sources{refusing_layer{}};
    CHECK(refused_at(include_tree::expand_text(required_text, document, sources, log), document));
}
