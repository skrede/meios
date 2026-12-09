#include "xacro_read_probe.h"
#include "xacro_include_tree.h"
#include "load_include_options_fixture.h"

#include <meios/xacro.h>

#include <meios/io/source_stack.h>
#include <meios/io/bundle_source.h>
#include <meios/io/directory_source.h>

#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/diagnostic_code.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <filesystem>
#include <initializer_list>

using include_options_fixture::expand_with;
using include_options_fixture::served_climb;
using include_options_fixture::expand_top_with;

namespace
{

const std::string top_a = include_tree::include("package://pkg/urdf/a.xacro");

}

TEST_CASE("a climb that names nothing refuses and consults no source", "[urdf][xacro][include][options]")
{
    const include_tree::tree held;
    held.write("root/missing.xacro", include_tree::binds("from_root"));
    const std::filesystem::path inner = held.write("doc/sub/inner.xacro", include_tree::reads_leaf("../missing.xacro"));
    std::vector<xacro_probe::captured> records;
    meios::log_sink_f log{ xacro_probe::recorder{ records } };
    meios::source_stack sources{ meios::directory_source{ held.root() / "root", log } };

    const include_tree::expansion_result out = expand_with(inner, sources, log, meios::include_options{});
    REQUIRE_FALSE(out.has_value());
    REQUIRE(out.error().code == meios::diagnostic_code::unresolved_include);
    REQUIRE_FALSE(include_tree::renders_link(out, "from_root"));
    REQUIRE(xacro_probe::errors(records) == 1);
}

TEST_CASE("a climbing spelling with a package refuses as escaping its source root", "[urdf][xacro][include][options]")
{
    const include_tree::tree held;
    held.write("root/x.xacro", include_tree::binds("from_root"));
    const std::filesystem::path top = held.write("doc/top.xacro", include_tree::reads_leaf("package://pkg/../x.xacro"));
    std::vector<xacro_probe::captured> records;
    meios::log_sink_f log{ xacro_probe::recorder{ records } };
    meios::source_stack sources{ meios::directory_source{ held.root() / "root", log } };

    const include_tree::expansion_result out = expand_with(top, sources, log, meios::include_options{});
    REQUIRE_FALSE(out.has_value());
    REQUIRE(out.error().code == meios::diagnostic_code::xacro_structural_error);
    REQUIRE(out.error().message.find("escapes the source root") != std::string::npos);
}

TEST_CASE("a climb that stays inside the document's directory takes the ordinary lookup", "[urdf][xacro][include][options]")
{
    const include_tree::tree held;
    held.write("root/x.xacro", include_tree::binds("from_root"));
    held.write("doc/sub/other.xacro", include_tree::binds("other"));
    const std::filesystem::path top = held.write("doc/top.xacro", include_tree::reads_leaf("sub/../x.xacro"));
    meios::log_sink log;
    meios::source_stack sources{ meios::directory_source{ held.root() / "root", log } };

    const include_tree::expansion_result out = expand_with(top, sources, log, meios::include_options{});
    REQUIRE_FALSE(out.has_value());
    REQUIRE(out.error().message == "xacro:include could not resolve \"sub/../x.xacro\": looked for it beside the document that writes it");
}

TEST_CASE("a served document's climb that stays inside its directory resolves through its layer", "[urdf][xacro][include][options]")
{
    std::vector<xacro_probe::captured> records;
    meios::log_sink_f log{ xacro_probe::recorder{ records } };
    meios::source_stack sources{ served_climb(log, "sub/../b.xacro", "pkg", "urdf/b.xacro", "sibling") };

    REQUIRE(include_tree::renders_link(expand_top_with(top_a, sources, log, meios::include_options{}), "sibling"));
    REQUIRE(xacro_probe::errors(records) == 0);
}

TEST_CASE("a served document's climb inside its package resolves through its layer whatever was included first", "[urdf][xacro][include][options]")
{
    std::vector<xacro_probe::captured> records;
    meios::log_sink_f log{ xacro_probe::recorder{ records } };
    meios::source_stack alone{ served_climb(log, "../common.xacro", "pkg", "common.xacro", "common") };
    meios::source_stack after{ served_climb(log, "../common.xacro", "pkg", "common.xacro", "common") };

    const include_tree::expansion_result cold = expand_top_with(top_a, alone, log, meios::include_options{});
    const include_tree::expansion_result warm = expand_top_with(include_tree::include("package://pkg/common.xacro") + top_a, after, log, meios::include_options{});
    REQUIRE(include_tree::renders_link(cold, "common"));
    REQUIRE(include_tree::renders_link(warm, "common"));
    REQUIRE(cold->document == warm->document);
}

TEST_CASE("a served document's climb out of its package refuses whatever was included first", "[urdf][xacro][include][options]")
{
    std::vector<xacro_probe::captured> records;
    meios::log_sink_f log{ xacro_probe::recorder{ records } };
    meios::source_stack alone{ served_climb(log, "../../other/x.xacro", "other", "x.xacro", "other") };
    meios::source_stack after{ served_climb(log, "../../other/x.xacro", "other", "x.xacro", "other") };

    const include_tree::expansion_result cold = expand_top_with(top_a, alone, log, meios::include_options{});
    const include_tree::expansion_result warm = expand_top_with(include_tree::include("package://other/x.xacro") + top_a, after, log, meios::include_options{});
    for(const include_tree::expansion_result &out : { cold, warm })
    {
        REQUIRE_FALSE(out.has_value());
        REQUIRE(out.error().code == meios::diagnostic_code::xacro_structural_error);
        REQUIRE(out.error().message.find("\"../../other/x.xacro\"") != std::string::npos);
        REQUIRE(out.error().message.find("\"pkg\"") != std::string::npos);
    }
}

TEST_CASE("a bundle-served document's climb reads where the operating system resolves it", "[urdf][xacro][include][options]")
{
    const include_tree::tree held;
    held.write("root/pkg/urdf/a.xacro", include_tree::robot(include_tree::include("../../other/x.xacro")));
    held.write("root/other/x.xacro", include_tree::binds("other"));
    std::vector<xacro_probe::captured> records;
    meios::log_sink_f log{ xacro_probe::recorder{ records } };
    meios::source_stack sources{ meios::bundle_source{ held.root() / "root", log } };

    REQUIRE(include_tree::renders_link(expand_top_with(top_a, sources, log, meios::include_options{}), "other"));
    REQUIRE(xacro_probe::errors(records) == 0);
}

TEST_CASE("a climb with an over-long name names where it looked, a failed look on POSIX and a miss on Windows", "[urdf][xacro][include][options]")
{
    const include_tree::tree held;
    const std::filesystem::path top = held.write("doc/top.xacro", include_tree::reads_leaf("../" + std::string(300, 'n') + ".xacro"));
    std::vector<xacro_probe::captured> records;
    meios::log_sink_f log{ xacro_probe::recorder{ records } };
    meios::source_stack sources;

    const include_tree::expansion_result out = expand_with(top, sources, log, meios::include_options{});
    REQUIRE_FALSE(out.has_value());
    REQUIRE(out.error().code == meios::diagnostic_code::unresolved_include);
#ifdef _WIN32
    REQUIRE(out.error().message == "xacro:include could not resolve \"../" + std::string(300, 'n') + ".xacro\": looked for it beside the document that writes it");
    REQUIRE_FALSE(out.error().cause.has_value());
#else
    REQUIRE(out.error().message.starts_with("xacro:include could not look for \""));
    REQUIRE(out.error().message.find(" at \"") != std::string::npos);
    REQUIRE(out.error().cause.has_value());
#endif
}
