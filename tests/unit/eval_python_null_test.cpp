#include "eval_python_fixture.h"

#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <string>
#include <vector>
#include <utility>
#include <optional>
#include <functional>
#include <string_view>

namespace
{

// The shared fixture's tally counts errors only, so a case asserting that nothing is logged needs a
// sink that keeps every level.
struct journal
{
    struct record
    {
        meios::level lvl;
        std::string where;
        std::string message;
        meios::diagnostic_code code;
    };

    std::vector<record> records;

    void operator()(meios::level lvl, const std::string &message)
    {
        records.push_back({ lvl, std::string{}, message, meios::diagnostic_code::unspecified });
    }

    void operator()(meios::level lvl, const meios::source_location &at, const std::string &message)
    {
        records.push_back({ lvl, meios::to_string(at), message, meios::diagnostic_code::unspecified });
    }

    // Without this overload log_sink_f degrades a coded record to the located one, so the code a
    // relocating sink synthesizes is invisible and nothing can assert it.
    void operator()(meios::level lvl, meios::diagnostic_code code, const meios::source_location &at,
                    const std::string &message)
    {
        records.push_back({ lvl, meios::to_string(at), message, code });
    }
};

struct journaled
{
    expansion_result expanded;
    std::vector<journal::record> records;
};

journaled expand_journalled(std::string_view document, meios::eval_policy policy,
                            std::optional<std::string> yaml = std::nullopt)
{
    journal recorded;
    meios::log_sink_f sink{ std::ref(recorded) };
    meios::eval_scope scope;
    if(yaml)
        install_yaml(scope, std::move(*yaml));
    meios::source_stack sources;
    const auto handle = std::make_shared<meios::evaluator_handle>(meios::python_evaluator{});
    expansion_result out = meios::expand(document, scope, sources, "robot.xacro",
                                         meios::expansion_limits{}, policy, handle, sink);
    return journaled{ std::move(out), std::move(recorded.records) };
}

std::string body_document(std::string_view body)
{
    return std::string(header) + std::string(body) + "</robot>";
}

bool renders_quietly(const journaled &result, std::string_view span)
{
    REQUIRE(result.expanded.has_value());
    INFO(result.expanded->document);
    CHECK(result.records.empty());
    return result.expanded->document.find(span) != std::string::npos;
}

}

TEST_CASE("a null result renders None and reports nothing", "[eval_python]")
{
    const journaled resolved = expand_journalled(span_document("${None}"), meios::eval_policy::fail);
    REQUIRE(renders_quietly(resolved, "<l>None</l>"));
}

TEST_CASE("a null result in mixed text renders None", "[eval_python]")
{
    const journaled resolved = expand_journalled(span_document("a${None}b"), meios::eval_policy::fail);
    REQUIRE(renders_quietly(resolved, "<l>aNoneb</l>"));
}

TEST_CASE("a yaml key written with no value flattens as None under every policy", "[eval_python]")
{
    const meios::eval_policy policies[] = { meios::eval_policy::fail, meios::eval_policy::warn,
                                            meios::eval_policy::skip };
    for(meios::eval_policy policy : policies)
    {
        const journaled resolved = expand_journalled(yaml_document("${config['empty']}"), policy,
                                                     "empty:\n");
        CHECK(renders_quietly(resolved, "<l>None</l>"));
    }
}

TEST_CASE("a string spelled None is a string and reports nothing", "[eval_python]")
{
    const journaled resolved = expand_journalled(span_document("${'None'}"), meios::eval_policy::fail);
    REQUIRE(renders_quietly(resolved, "<l>None</l>"));
}

TEST_CASE("a null bound to an eager property stays null", "[eval_python]")
{
    const std::string body = R"(<xacro:property name="a" value="${None}" lazy_eval="false"/><l>${a != None}_${a is None}</l>)";
    REQUIRE(renders_quietly(expand_journalled(body_document(body), meios::eval_policy::fail), "<l>False_True</l>"));
}

TEST_CASE("a null bound to a lazy property stays null", "[eval_python]")
{
    const std::string body = R"(<xacro:property name="a" value="${None}"/><l>${a == None}</l>)";
    REQUIRE(renders_quietly(expand_journalled(body_document(body), meios::eval_policy::fail), "<l>True</l>"));
}

TEST_CASE("a null passed to a macro parameter stays null", "[eval_python]")
{
    const std::string body = R"(<xacro:macro name="m" params="x"><l>${x == None}</l></xacro:macro><xacro:m x="${None}"/>)";
    REQUIRE(renders_quietly(expand_journalled(body_document(body), meios::eval_policy::fail), "<l>True</l>"));
}

TEST_CASE("a property holding the text None is a string, not null", "[eval_python]")
{
    const std::string body = R"(<xacro:property name="a" value="None"/><l>${a == None}</l>)";
    REQUIRE(renders_quietly(expand_journalled(body_document(body), meios::eval_policy::fail), "<l>False</l>"));
}

TEST_CASE("a condition over null reads as false", "[eval_python]")
{
    const std::string body = R"(<xacro:if value="${None}"><l>taken</l></xacro:if><xacro:unless value="${None}"><l>skipped</l></xacro:unless>)";
    const journaled resolved = expand_journalled(body_document(body), meios::eval_policy::fail);
    REQUIRE(renders_quietly(resolved, "<l>skipped</l>"));
    CHECK(resolved.expanded->document.find("taken") == std::string::npos);
}

TEST_CASE("a condition over a property bound to null reads as false", "[eval_python]")
{
    const std::string body = R"(<xacro:property name="a" value="${None}"/><xacro:if value="${a}"><l>taken</l></xacro:if><xacro:unless value="${a}"><l>skipped</l></xacro:unless>)";
    const journaled resolved = expand_journalled(body_document(body), meios::eval_policy::fail);
    REQUIRE(renders_quietly(resolved, "<l>skipped</l>"));
    CHECK(resolved.expanded->document.find("taken") == std::string::npos);
}
