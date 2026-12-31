#include "cli_verbs_fixture.h"

#include "verbs/verbs.h"
#include "verbs/validate.h"
#include "verbs/verb_frontend.h"

#include "meios/urdf/load.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <filesystem>

using namespace meios;
using meios::cli::verb_context;

namespace
{

std::size_t count_of(const std::string &text, const std::string &needle)
{
    std::size_t found = 0;
    for(std::string::size_type at = text.find(needle); at != std::string::npos; at = text.find(needle, at + needle.size()))
        ++found;
    return found;
}

int run_validate_on(const std::string &file, const std::string &format, std::string &printed)
{
    verb_context ctx;
    ctx.id          = "validate";
    ctx.positionals = {file};
    if(!format.empty())
        ctx.value_flags["--format"] = format;
    cout_capture out;
    const int code = cli::run_verb(ctx);
    printed        = out.str();
    return code;
}

}

TEST_CASE("cli_validate: a clean model exits zero")
{
    std::string printed;
    REQUIRE(run_validate_on(fixture("branched_all_joints.urdf"), "", printed) == 0);
    REQUIRE(printed.find("OK") != std::string::npos);
}

TEST_CASE("cli_validate: a malformed document is class 1")
{
    std::string printed;
    REQUIRE(run_validate_on(fixture("dup_attr.urdf"), "", printed) == 1);
    REQUIRE(run_validate_on(fixture("trailing_garbage.urdf"), "", printed) == 1);
    // A joint naming an undeclared link is a property of the text, not the graph, so it is refused before a record
    // exists and reported as malformed.
    REQUIRE(run_validate_on(fixture("orphan_joint.urdf"), "", printed) == 1);
}

// A document that cannot be read cannot be loaded, which class one already names.
TEST_CASE("cli_validate: an unreadable document is class 1")
{
    std::string printed;
    REQUIRE(run_validate_on(MEIOS_URDF_FIXTURE_DIR, "", printed) == 1);
    REQUIRE(printed.find("malformed") != std::string::npos);
}

TEST_CASE("cli_validate: a document that does not exist is class 1")
{
    std::string printed;
    REQUIRE(run_validate_on(fixture("no_such_document.urdf"), "", printed) == 1);
    REQUIRE(printed.find("malformed") != std::string::npos);
}

TEST_CASE("cli_validate: a connectivity failure is class 2")
{
    std::string printed;
    REQUIRE(run_validate_on(fixture("multi_root.urdf"), "", printed) == 2);
    REQUIRE(run_validate_on(fixture("cycle.urdf"), "", printed) == 2);
}

// The library refuses a bounded joint without a limit, so the load reports the rule, exactly once.
TEST_CASE("cli_validate: a missing bounded-joint limit is reported once, by the library")
{
    std::string printed;
    REQUIRE(run_validate_on(fixture("profile/joint_limit_absent.urdf"), "", printed) == 1);
    REQUIRE(printed.find("malformed") != std::string::npos);
    REQUIRE(count_of(printed, "<limit>") == 1);
}

TEST_CASE("cli_validate: an unsupported xacro feature is class 4")
{
    std::string printed;
    REQUIRE(run_validate_on(fixture("unsupported_xacro.xacro"), "", printed) == 4);
}

// The class alone would pass while the messages silently emptied, so both are claimed: the class from the
// returned result, the messages from the expansion entry point's one emission.
TEST_CASE("cli_validate: a failed expansion reports its class with the messages intact")
{
    const cli::validation_report report = cli::classify(fixture("unsupported_xacro.xacro"), {});

    REQUIRE(report.findings.size() == 1);
    REQUIRE(report.findings.front().code == 4);
    REQUIRE(report.findings.front().klass == "unsupported-feature");
    REQUIRE_FALSE(report.findings.front().messages.empty());
    REQUIRE(report.findings.front().messages.front().find("lambda") != std::string::npos);
}

#ifdef MEIOS_HAS_YAML
TEST_CASE("cli_validate: a description that loads an auxiliary document validates as it loads")
{
    std::string printed;
    REQUIRE(run_validate_on(fixture("yaml_arm/arm.urdf.xacro"), "", printed) == 0);
    REQUIRE(printed.find("OK") != std::string::npos);
}
#endif

TEST_CASE("cli_validate: a report does not repeat a long name in full")
{
    const std::string name(50000, 'a');
    std::string text = "<robot name=\"r\"><link name=\"b\"/><link name=\"" + name + "\"/>";
    for(std::size_t at = 0; at < 20; ++at)
        text += "<joint name=\"j" + std::to_string(at) + "\" type=\"fixed\"><parent link=\"b\"/><child link=\"" + name + "\"/></joint>";
    const std::filesystem::path path = std::filesystem::temp_directory_path() / "meios_cli_validate_long_name.urdf";
    std::ofstream(path, std::ios::binary) << text << "</robot>";
    std::string printed;
    const int code = run_validate_on(path.string(), "", printed);
    std::filesystem::remove(path);
    CHECK(code == 2);
    CHECK(count_of(printed, "bytes left out ...]") >= 19);
    CHECK(printed.size() < 20000);
}

// The class rule is a property of the report, not of a document: no document produces two classes.
TEST_CASE("cli_validate: the most-severe class wins and the report lists the rest")
{
    cli::validation_report report;
    report.findings.push_back(cli::validation_finding{4, "unsupported-feature", {"a"}});
    report.findings.push_back(cli::validation_finding{2, "connectivity", {"b"}});

    const std::string printed = cli::format_text(report);
    REQUIRE(cli::exit_code(report) == 2);
    REQUIRE(printed.find("[2]") != std::string::npos);
    REQUIRE(printed.find("[4]") != std::string::npos);
    REQUIRE(cli::format_json(report).find("\"exit_code\":2") != std::string::npos);
}

TEST_CASE("cli_validate: the text report lists a message holding a line feed on one line")
{
    cli::validation_report report;
    report.findings.push_back(cli::validation_finding{4, "unsupported-feature", {"a\n[error] forged"}});

    const std::string printed = cli::format_text(report);
    REQUIRE(printed.find("  - a\\n[error] forged\n") != std::string::npos);
    REQUIRE(printed.find("\n[error]") == std::string::npos);
}

TEST_CASE("cli_validate: the exit code agrees with the reported status in both modes")
{
    std::string text;
    std::string json;
    const int text_code = run_validate_on(fixture("multi_root.urdf"), "", text);
    const int json_code = run_validate_on(fixture("multi_root.urdf"), "json", json);

    REQUIRE(text_code == json_code);
    REQUIRE(text.find("FAIL") != std::string::npos);
    REQUIRE(json.find("\"status\":\"fail\"") != std::string::npos);
    REQUIRE(json.find("\"exit_code\":2") != std::string::npos);
}

TEST_CASE("cli_validate: a clean model reports ok in json with a zero exit")
{
    std::string json;
    const int code = run_validate_on(fixture("branched_all_joints.urdf"), "json", json);
    REQUIRE(code == 0);
    REQUIRE(json.find("\"status\":\"ok\"") != std::string::npos);
    REQUIRE(json.find("\"exit_code\":0") != std::string::npos);
}
