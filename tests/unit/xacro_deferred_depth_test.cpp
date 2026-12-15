#include "xacro_include_tree.h"

#include <meios/xacro.h>

#include <meios/io/source_stack.h>

#include <meios/diagnostic/level.h>
#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/diagnostic_code.h>
#include <meios/diagnostic/source_location.h>
#include <meios/diagnostic/operation_failure.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <utility>
#include <algorithm>

namespace
{

struct heard
{
    meios::level lvl;
    meios::diagnostic_code code;
    std::string message;
};

struct outcome
{
    include_tree::expansion_result result;
    std::vector<heard> records;
};

struct recorder
{
    std::vector<heard> &records;

    void operator()(meios::level lvl, const std::string &message)
    {
        records.push_back({lvl, meios::diagnostic_code::unspecified, message});
    }

    void operator()(meios::level lvl, const meios::source_location &, const std::string &message)
    {
        records.push_back({lvl, meios::diagnostic_code::unspecified, message});
    }

    void operator()(meios::level lvl, meios::diagnostic_code code, const meios::source_location &, const std::string &message)
    {
        records.push_back({lvl, code, message});
    }

    void operator()(meios::level lvl, meios::diagnostic_code code, const meios::source_location &, const meios::operation_failure &, const std::string &message)
    {
        records.push_back({lvl, code, message});
    }
};

outcome expand_body(const std::string &body, meios::eval_policy policy = meios::eval_policy::fail)
{
    std::vector<heard> records;
    meios::log_sink_f log{recorder{records}};
    meios::source_stack sources{};
    meios::eval_scope scope;
    const std::string source = "<robot name=\"r\" xmlns:xacro=\"http://www.ros.org/wiki/xacro\">\n" + body + "</robot>";
    auto result = meios::expand(source, scope, sources, "inline.xacro", meios::expansion_limits{}, policy, {}, log);
    return outcome{std::move(result), std::move(records)};
}

std::string property(std::size_t at, const std::string &value)
{
    return "<xacro:property name=\"p" + std::to_string(at) + "\" value=\"" + value + "\"/>\n";
}

std::vector<std::string> chain_lines(std::size_t levels, const std::string &open, const std::string &close, const std::string &last)
{
    std::vector<std::string> lines;
    for(std::size_t at = 0; at < levels; ++at)
        lines.push_back(property(at, "${" + open + "p" + std::to_string(at + 1) + close + "}"));
    lines.push_back(property(levels, last));
    return lines;
}

std::string joined(const std::vector<std::string> &lines)
{
    std::string body;
    for(const std::string &line : lines)
        body += line;
    return body;
}

std::string chain(std::size_t levels, const std::string &open = "", const std::string &close = "", const std::string &last = "1")
{
    return joined(chain_lines(levels, open, close, last)) + "<link name=\"l${p0}\"/>\n";
}

bool renders(const std::string &body, const std::string &name)
{
    const outcome out = expand_body(body);
    return out.records.empty() && include_tree::renders_link(out.result, name);
}

std::size_t occurrences(const std::string &text, const std::string &part)
{
    std::size_t count = 0;
    for(std::size_t at = text.find(part); at != std::string::npos; at = text.find(part, at + part.size()))
        ++count;
    return count;
}

}

TEST_CASE("a bare chain of 164 deferred properties renders, defined forward and backward, and so does one of 2 000", "[xacro][deferred]")
{
    CHECK(renders(chain(164), "l1"));
    std::vector<std::string> backward = chain_lines(164, "", "", "1");
    std::reverse(backward.begin(), backward.end());
    CHECK(renders(joined(backward) + "<link name=\"l${p0}\"/>\n", "l1"));
    CHECK(renders(chain(2'000), "l1"));
}

TEST_CASE("an arithmetic and a parenthesized chain of 164 deferred properties render", "[xacro][deferred]")
{
    CHECK(renders(chain(164, "", " + 1", "0"), "l164"));
    CHECK(renders(chain(164, "(", ")"), "l1"));
}

TEST_CASE("a cycle through 200 deferred properties refuses once, naming every property on it", "[xacro][deferred]")
{
    const outcome out = expand_body(chain(199, "", "", "${p0}"));
    REQUIRE_FALSE(out.result.has_value());
    REQUIRE(out.records.size() == 1);
    const std::string &message = out.records.front().message;
    CHECK(out.records.front().code == meios::diagnostic_code::xacro_structural_error);
    CHECK(message.rfind("the value of 'p0' depends on itself: p0 (inline.xacro:2) -> p1 (inline.xacro:3) -> ", 0) == 0);
    CHECK(message.find("p199 (inline.xacro:201) -> p0") != std::string::npos);
    CHECK(occurrences(message, " -> ") == 200);
}

TEST_CASE("a refusal at the end of a chain of 40 is one record composed through every level, innermost first", "[xacro][deferred]")
{
    const outcome out = expand_body(chain(40, "", "", "${1 / 0}"));
    REQUIRE_FALSE(out.result.has_value());
    REQUIRE(out.records.size() == 1);
    const std::string &message = out.records.front().message;
    CHECK(out.records.front().code == meios::diagnostic_code::expression_error);
    CHECK(occurrences(message, " when evaluating '") == 41);
    CHECK(message.find("when evaluating 'p40' (defined at inline.xacro:42), read at inline.xacro:41") != std::string::npos);
    CHECK(message.find("when evaluating 'p0' (defined at inline.xacro:2), read at inline.xacro:43") != std::string::npos);
    CHECK(message.find("'p40'") < message.find("'p39'"));
    CHECK(out.result.error().message == message);
}

TEST_CASE("a warning from a property read before a long chain reaches the log once, as one pass would", "[xacro][deferred]")
{
    const std::string head = "<xacro:property name=\"w\" value=\"${'a'.upper()}\"/>\n";
    for(const std::size_t levels : {std::size_t{2}, std::size_t{40}})
    {
        INFO(levels << " levels");
        std::vector<std::string> lines = chain_lines(levels, "", "", "1");
        lines.front() = property(0, "x${w}${p1}");
        const outcome out = expand_body(head + joined(lines) + "<link name=\"l${p0}\"/>\n", meios::eval_policy::warn);
        REQUIRE(out.result.has_value());
        CHECK(out.records.size() == 1);
        CHECK(out.records.front().lvl == meios::level::warn);
    }
}
