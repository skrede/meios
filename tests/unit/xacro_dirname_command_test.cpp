#include "xacro_read_probe.h"
#include "xacro_include_tree.h"

#include <meios/xacro.h>

#include <meios/io/source_stack.h>

#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/diagnostic_code.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <filesystem>
#include <system_error>

namespace
{

std::string names_directory()
{
    return include_tree::robot("<link name=\"$(dirname)\"/>");
}

}

TEST_CASE("the directory command names the absolute directory of a document named by a bare file name", "[xacro][subst][cmd][dirname]")
{
    const include_tree::tree held;
    held.write("doc/top.xacro", names_directory());
    std::vector<xacro_probe::captured> records;
    meios::log_sink_f log{xacro_probe::recorder{records}};
    meios::source_stack sources;

    const include_tree::working_directory here(held.root() / "doc");
    const std::string directory = std::filesystem::current_path().generic_string();
    REQUIRE(include_tree::renders_link(include_tree::expand_file("top.xacro", sources, log), directory));
    REQUIRE(xacro_probe::errors(records) == 0);
}

TEST_CASE("the directory command names the parent of a document named by an absolute path", "[xacro][subst][cmd][dirname]")
{
    const include_tree::tree held;
    const std::filesystem::path top = held.write("doc/top.xacro", names_directory());
    std::vector<xacro_probe::captured> records;
    meios::log_sink_f log{xacro_probe::recorder{records}};
    meios::source_stack sources;

    REQUIRE(include_tree::renders_link(include_tree::expand_file(top, sources, log), top.parent_path().generic_string()));
    REQUIRE(xacro_probe::errors(records) == 0);
}

TEST_CASE("the directory command names the normalized directory of a document named by a relative path with dot or parent elements", "[xacro][subst][cmd][dirname]")
{
    const include_tree::tree held;
    held.write("doc/top.xacro", names_directory());
    std::vector<xacro_probe::captured> records;
    meios::log_sink_f log{xacro_probe::recorder{records}};
    meios::source_stack sources;

    const include_tree::working_directory here(held.root() / "doc");
    const std::string directory = std::filesystem::current_path().generic_string();
    for(const std::filesystem::path spelled : {"./top.xacro", "../doc/top.xacro", "./.././doc/./top.xacro"})
    {
        INFO(spelled.generic_string());
        CHECK(include_tree::renders_link(include_tree::expand_file(spelled, sources, log), directory));
    }
    REQUIRE(xacro_probe::errors(records) == 0);
}

TEST_CASE("the directory command names the normalized directory of a document named by an absolute path with parent elements", "[xacro][subst][cmd][dirname]")
{
    const include_tree::tree held;
    const std::filesystem::path top = held.write("doc/top.xacro", names_directory());
    std::vector<xacro_probe::captured> records;
    meios::log_sink_f log{xacro_probe::recorder{records}};
    meios::source_stack sources;

    const std::filesystem::path spelled = held.root() / "doc" / ".." / "doc" / "top.xacro";
    REQUIRE(include_tree::renders_link(include_tree::expand_file(spelled, sources, log), top.parent_path().generic_string()));
    REQUIRE(xacro_probe::errors(records) == 0);
}

TEST_CASE("the directory command in a macro body defined in an included file names the calling document's directory", "[xacro][subst][cmd][dirname]")
{
    const include_tree::tree held;
    held.write("doc/inc/defs.xacro", include_tree::robot("<xacro:macro name=\"m\" params=\"\"><link name=\"$(dirname)\"/></xacro:macro>"));
    const std::filesystem::path top = held.write("doc/top.xacro", include_tree::robot(include_tree::include("inc/defs.xacro") + "<xacro:m/>"));
    std::vector<xacro_probe::captured> records;
    meios::log_sink_f log{xacro_probe::recorder{records}};
    meios::source_stack sources;

    REQUIRE(include_tree::renders_link(include_tree::expand_file(top, sources, log), top.parent_path().generic_string()));
    REQUIRE(xacro_probe::errors(records) == 0);
}

TEST_CASE("the directory command refuses in a document expanded without a file name", "[xacro][subst][cmd][dirname]")
{
    std::vector<xacro_probe::captured> records;
    meios::log_sink_f log{xacro_probe::recorder{records}};
    meios::source_stack sources;

    const include_tree::expansion_result refused = include_tree::expand_text(names_directory(), "", sources, log);
    REQUIRE_FALSE(refused.has_value());
    CHECK(refused.error().code == meios::diagnostic_code::unknown_substitution);
    CHECK(refused.error().message.find("expanded without a file name") != std::string::npos);
}

TEST_CASE("the directory command folds a parent step after a linked directory lexically", "[xacro][subst][cmd][dirname]")
{
    const include_tree::tree held;
    std::filesystem::create_directories(held.root() / "elsewhere" / "sub");
    std::error_code refused;
    std::filesystem::create_directory_symlink(held.root() / "elsewhere" / "sub", held.root() / "link", refused);
    if(refused)
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }
    held.write(include_tree::reduces_parent_lexically ? "doc/t.xacro" : "elsewhere/doc/t.xacro", names_directory());
    std::vector<xacro_probe::captured> records;
    meios::log_sink_f log{xacro_probe::recorder{records}};
    meios::source_stack sources;

    const std::filesystem::path spelled = held.root() / "link" / ".." / "doc" / "t.xacro";
    REQUIRE(include_tree::renders_link(include_tree::expand_file(spelled, sources, log), (held.root() / "doc").generic_string()));
    REQUIRE(xacro_probe::errors(records) == 0);
}
