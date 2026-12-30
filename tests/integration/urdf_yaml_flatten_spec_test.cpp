#include "urdf_yaml_flatten_fixture.h"

#include "../unit/yaml_escape_tree.h"

#include <meios/urdf.h>
#include <meios/model.h>
#include <meios/xacro.h>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <fstream>
#include <utility>
#include <optional>
#include <filesystem>
#include <functional>
#include <string_view>

namespace
{

attempt flatten(const std::filesystem::path &path, meios::eval_policy policy, const std::vector<std::filesystem::path> &roots)
{
    journal book;
    meios::log_sink_f sink{std::ref(book)};
    meios::urdf_load_options opts                                      = python_options();
    opts.eval                                                     = policy;
    opts.package_roots                                            = roots;
    meios::expected<meios::load_result, meios::load_error> loaded = meios::load_urdf(path, opts, sink);
    if(!loaded)
        return {book.errors, book.report + loaded.error().message, std::nullopt};
    return {book.errors, std::move(book.report), std::move(loaded->robot)};
}

// The diagnostic echoes the offending expression, so the leak probe looks for the target file's content instead.
void expect_refused(const attempt &got)
{
    REQUIRE_FALSE(got.robot.has_value());
    REQUIRE(got.errors >= 1);
    REQUIRE(got.report.find("uncontained-yaml-path") != std::string::npos);
    REQUIRE(got.report.find(yaml_escape::canary) == std::string::npos);
}

std::filesystem::path escaping_document(const yaml_escape::tree &escape, std::string_view name, const std::string &spec)
{
    const std::filesystem::path document = escape.root() / name;
    std::ofstream(document, std::ios::binary) << "<?xml version=\"1.0\"?>\n"
                                                 "<robot xmlns:xacro=\"http://ros.org/wiki/xacro\" name=\"yaml_escape\">\n"
                                                 "  <xacro:property name=\"config\" value=\"${xacro.load_yaml('"
                                              << spec
                                              << "')}\"/>\n"
                                                 "  <link name=\"base_link\"/>\n"
                                                 "  <link name=\"shoulder_link\"/>\n"
                                                 "  <joint name=\"shoulder_joint\" type=\"fixed\">\n"
                                                 "    <parent link=\"base_link\"/>\n"
                                                 "    <child link=\"shoulder_link\"/>\n"
                                                 "    <origin xyz=\"0 0 ${len(config)}\" rpy=\"0 0 0\"/>\n"
                                                 "  </joint>\n"
                                                 "</robot>\n";
    return document;
}

std::string traversal_spec()
{
    return "../" + std::string(yaml_escape::escaped_name);
}

}

TEST_CASE("a package-qualified yaml spec resolves through the source stack", "[urdf][yaml][flatten]")
{
    expect_shoulder(flatten(fixture("yaml_pkg/package.urdf.xacro"), meios::eval_policy::fail, fixture_roots()), 0.25, 1.5);
}

TEST_CASE("a find token written inside an expression resolves the same way", "[urdf][yaml][flatten]")
{
    expect_shoulder(flatten(fixture("yaml_pkg/find.urdf.xacro"), meios::eval_policy::fail, fixture_roots()), 0.25, 1.5);
}

// The decoy beside the top-level document carries different values, so reading the wrong
// directory would succeed with the wrong numbers rather than merely fail to resolve.
TEST_CASE("a bare yaml spec resolves against the including document, not the top-level one", "[urdf][yaml][flatten]")
{
    const attempt got = flatten(fixture("yaml_pkg/includer.urdf.xacro"), meios::eval_policy::fail, fixture_roots());
    expect_shoulder(got, 0.75, 2.5);
    REQUIRE(find_joint(*got.robot, "shoulder_joint")->origin.translation.z != Catch::Approx(0.11));
}

TEST_CASE("an absolute yaml spec fails the load and leaks no file content", "[urdf][yaml][flatten]")
{
    const yaml_escape::tree escape;
    const std::filesystem::path document = escaping_document(escape, "absolute.urdf.xacro", escape.escaped_file().generic_string());
    expect_refused(flatten(document, meios::eval_policy::fail, {escape.root()}));
}

TEST_CASE("a traversal-escaping yaml spec fails the load and leaks no file content", "[urdf][yaml][flatten]")
{
    const yaml_escape::tree escape;
    const std::filesystem::path document = escaping_document(escape, "traversal.urdf.xacro", traversal_spec());
    expect_refused(flatten(document, meios::eval_policy::fail, {escape.root()}));
}

TEST_CASE("a yaml refusal still fails the load under the most lenient policy", "[urdf][yaml][flatten]")
{
    const yaml_escape::tree escape;
    const std::filesystem::path absolute  = escaping_document(escape, "absolute.urdf.xacro", escape.escaped_file().generic_string());
    const std::filesystem::path traversal = escaping_document(escape, "traversal.urdf.xacro", traversal_spec());
    expect_refused(flatten(absolute, meios::eval_policy::skip, {escape.root()}));
    expect_refused(flatten(traversal, meios::eval_policy::skip, {escape.root()}));
}

TEST_CASE("an accepted yaml spec loads identically under the most lenient policy", "[urdf][yaml][flatten]")
{
    expect_shoulder(flatten(fixture("yaml_pkg/package.urdf.xacro"), meios::eval_policy::skip, fixture_roots()), 0.25, 1.5);
}
