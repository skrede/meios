#include "yaml_escape_tree.h"
#include "yaml_resource_fixture.h"

#include <meios/diagnostic/log_sink.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <fstream>
#include <filesystem>
#include <functional>
#include <system_error>

using yaml_resource_test::probe;
using yaml_resource_test::says;
using yaml_resource_test::seed_tree;
using yaml_resource_test::tally;

TEST_CASE("a bare spec resolves against the document handed to the call", "[yaml][resource]")
{
    const std::filesystem::path root = seed_tree();
    tally counts;
    meios::log_sink_f sink{std::ref(counts)};
    probe under(sink, root, {});

    REQUIRE(under.loader("cfg.yaml", root / "docs" / "robot.xacro").value() == std::string("from: docs"));
    REQUIRE(under.loader("cfg.yaml", root / "other" / "robot.xacro").value() == std::string("from: other"));
    REQUIRE(under.loader("sub/cfg.yaml", root / "docs" / "robot.xacro").value() == std::string("from: docs-sub"));
    REQUIRE(counts.errors == 0);

    std::filesystem::remove_all(root);
}

TEST_CASE("a bare relative document name still reaches a resource beside it", "[yaml][resource]")
{
    const std::filesystem::path root = seed_tree();
    tally counts;
    meios::log_sink_f sink{std::ref(counts)};
    probe under(sink, root, {});

    const std::filesystem::path saved = std::filesystem::current_path();
    std::filesystem::current_path(root / "docs");
    const meios::text_resource_result text = under.loader("cfg.yaml", "robot.xacro");
    std::filesystem::current_path(saved);
    std::filesystem::remove_all(root);

    REQUIRE(text.value() == std::string("from: docs"));
    REQUIRE(counts.errors == 0);
}

TEST_CASE("a bare spec with no document refuses where a configured root holds the name", "[yaml][resource]")
{
    const std::filesystem::path root = seed_tree();
    tally counts;
    meios::log_sink_f sink{std::ref(counts)};
    probe under(sink, root, {root});

    const meios::text_resource_result loose = under.loader("loose.yaml", {});
    REQUIRE_FALSE(loose.has_value());
    CHECK(loose.error() == meios::text_resource_failure::unreachable);
    REQUIRE(counts.errors == 1);
    REQUIRE(says(counts, "could not resolve resource"));

    std::filesystem::remove_all(root);
}

TEST_CASE("an absolute spec is judged by where it lands, not by how it looks", "[yaml][resource]")
{
    const std::filesystem::path root = seed_tree();
    tally counts;
    meios::log_sink_f sink{std::ref(counts)};
    probe under(sink, root, {});

    const std::filesystem::path document = root / "docs" / "robot.xacro";
    REQUIRE(under.loader((root / "docs" / "cfg.yaml").string(), document).value() == std::string("from: docs"));
    REQUIRE(counts.errors == 0);

    const yaml_escape::tree escape;
    const meios::text_resource_result escaped = under.loader(escape.escaped_file().generic_string(), document);
    REQUIRE_FALSE(escaped.has_value());
    CHECK(escaped.error() == meios::text_resource_failure::uncontained);
    REQUIRE(counts.errors == 1);
    REQUIRE(says(counts, yaml_escape::escaped_name));
    REQUIRE_FALSE(says(counts, yaml_escape::canary));

    std::filesystem::remove_all(root);
}

TEST_CASE("a traversal spec is refused exactly once", "[yaml][resource]")
{
    const yaml_escape::tree escape;
    tally counts;
    meios::log_sink_f sink{std::ref(counts)};
    probe under(sink, escape.root(), {escape.root()});

    const meios::text_resource_result escaped = under.loader("../" + std::string(yaml_escape::escaped_name), escape.root() / "robot.xacro");
    REQUIRE_FALSE(escaped.has_value());
    CHECK(escaped.error() == meios::text_resource_failure::uncontained);
    REQUIRE(counts.errors == 1);
}

TEST_CASE("a link whose real target escapes the document directory is refused", "[yaml][resource]")
{
    const std::filesystem::path root = seed_tree();
    std::error_code ec;
    std::filesystem::create_symlink(root / "outside" / "secret.yaml", root / "docs" / "link.yaml", ec);
    if(ec)
    {
        std::filesystem::remove_all(root);
        SUCCEED("this host cannot create a symlink");
        return;
    }

    tally counts;
    meios::log_sink_f sink{std::ref(counts)};
    probe under(sink, {}, {});

    const meios::text_resource_result escaped = under.loader("link.yaml", root / "docs" / "robot.xacro");
    REQUIRE_FALSE(escaped.has_value());
    CHECK(escaped.error() == meios::text_resource_failure::uncontained);
    REQUIRE(counts.errors == 1);

    std::filesystem::remove_all(root);
}

TEST_CASE("a configured root reached through a link reads the resource it contains", "[yaml][resource]")
{
    const std::filesystem::path root = seed_tree();
    std::error_code ec;
    std::filesystem::create_directory_symlink(root / "docs", root / "docs-link", ec);
    if(ec)
    {
        std::filesystem::remove_all(root);
        SUCCEED("this host cannot create a symlink");
        return;
    }

    tally counts;
    meios::log_sink_f sink{std::ref(counts)};
    probe under(sink, {}, {root / "docs-link"});

    const meios::text_resource_result text = under.loader((root / "docs-link" / "cfg.yaml").string(), {});
    std::filesystem::remove_all(root);

    REQUIRE(text.value() == std::string("from: docs"));
    REQUIRE(counts.errors == 0);
}

TEST_CASE("an escaping link beside the document refuses even where a configured root holds the name", "[yaml][resource]")
{
    const std::filesystem::path root = seed_tree();
    std::ofstream(root / "pkg" / "link.yaml") << "from: package-link";
    std::error_code ec;
    std::filesystem::create_symlink(root / "outside" / "secret.yaml", root / "docs" / "link.yaml", ec);
    if(ec)
    {
        std::filesystem::remove_all(root);
        SUCCEED("this host cannot create a symlink");
        return;
    }

    tally counts;
    meios::log_sink_f sink{std::ref(counts)};
    probe under(sink, {}, {root / "pkg"});

    const meios::text_resource_result escaped = under.loader("link.yaml", root / "docs" / "robot.xacro");
    std::filesystem::remove_all(root);

    REQUIRE_FALSE(escaped.has_value());
    CHECK(escaped.error() == meios::text_resource_failure::uncontained);
    REQUIRE(counts.errors == 1);
}
