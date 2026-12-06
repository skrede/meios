#include "yaml_resource_fixture.h"

#include <meios/diagnostic/log_sink.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <fstream>
#include <filesystem>
#include <functional>

using yaml_resource_test::probe;
using yaml_resource_test::says;
using yaml_resource_test::seed_tree;
using yaml_resource_test::tally;

namespace
{

bool refused_as_missing(const meios::text_resource_result &text, const tally &counts)
{
    return !text.has_value() && text.error() == meios::text_resource_failure::unreachable && counts.errors == 1 && says(counts, "could not resolve resource");
}

}

TEST_CASE("a relative spec with nothing beside the document refuses where a configured root holds the name", "[yaml][resource]")
{
    const std::filesystem::path root = seed_tree();
    std::ofstream(root / "pkg" / "v.yaml") << "from: root-copy";
    tally counts;
    meios::log_sink_f sink{std::ref(counts)};
    probe under(sink, {}, {root / "pkg"});

    const meios::text_resource_result text = under.loader("v.yaml", root / "docs" / "robot.xacro");
    std::filesystem::remove_all(root);

    REQUIRE(refused_as_missing(text, counts));
}

TEST_CASE("a relative spec through a directory with nothing beside the document refuses where a configured root holds it", "[yaml][resource]")
{
    const std::filesystem::path root = seed_tree();
    std::filesystem::create_directories(root / "pkg" / "cfg");
    std::ofstream(root / "pkg" / "cfg" / "w.yaml") << "from: root-copy";
    tally counts;
    meios::log_sink_f sink{std::ref(counts)};
    probe under(sink, {}, {root / "pkg"});

    const meios::text_resource_result text = under.loader("cfg/w.yaml", root / "docs" / "robot.xacro");
    std::filesystem::remove_all(root);

    REQUIRE(refused_as_missing(text, counts));
}

TEST_CASE("an absolute spec under a configured root still reads", "[yaml][resource]")
{
    const std::filesystem::path root = seed_tree();
    tally counts;
    meios::log_sink_f sink{std::ref(counts)};
    probe under(sink, {}, {root / "pkg"});

    const meios::text_resource_result named   = under.loader((root / "pkg" / "cfg.yaml").string(), root / "docs" / "robot.xacro");
    const meios::text_resource_result unnamed = under.loader((root / "pkg" / "cfg.yaml").string(), {});
    std::filesystem::remove_all(root);

    REQUIRE(named.value() == std::string("from: package"));
    REQUIRE(unnamed.value() == std::string("from: package"));
    REQUIRE(counts.errors == 0);
}

TEST_CASE("a relative spec beside the document reads its own copy where a configured root holds another", "[yaml][resource]")
{
    const std::filesystem::path root = seed_tree();
    tally counts;
    meios::log_sink_f sink{std::ref(counts)};
    probe under(sink, {}, {root / "pkg"});

    const meios::text_resource_result text = under.loader("cfg.yaml", root / "docs" / "robot.xacro");
    std::filesystem::remove_all(root);

    REQUIRE(text.value() == std::string("from: docs"));
    REQUIRE(counts.errors == 0);
}
