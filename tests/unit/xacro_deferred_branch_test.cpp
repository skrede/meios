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

namespace
{

struct heard
{
    meios::level lvl;
    meios::diagnostic_code code;
    meios::source_location loc;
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
        records.push_back({lvl, meios::diagnostic_code::unspecified, {}, message});
    }

    void operator()(meios::level lvl, const meios::source_location &loc, const std::string &message)
    {
        records.push_back({lvl, meios::diagnostic_code::unspecified, loc, message});
    }

    void operator()(meios::level lvl, meios::diagnostic_code code, const meios::source_location &loc, const std::string &message)
    {
        records.push_back({lvl, code, loc, message});
    }

    void operator()(meios::level lvl, meios::diagnostic_code code, const meios::source_location &loc, const meios::operation_failure &, const std::string &message)
    {
        records.push_back({lvl, code, loc, message});
    }
};

outcome expand_body(const std::string &body)
{
    std::vector<heard> records;
    meios::log_sink_f log{recorder{records}};
    meios::source_stack sources{};
    meios::eval_scope scope;
    const std::string source = "<robot name=\"r\" xmlns:xacro=\"http://www.ros.org/wiki/xacro\">\n" + body + "</robot>";
    auto result              = meios::expand(source, scope, sources, "inline.xacro", meios::expansion_limits{}, log);
    return outcome{std::move(result), std::move(records)};
}

std::string property(const std::string &name, const std::string &value)
{
    return "<xacro:property name=\"" + name + "\" value=\"" + value + "\"/>\n";
}

std::string chain(std::size_t levels, const std::string &step)
{
    std::string body;
    for(std::size_t at = 0; at < levels; ++at)
        body += property("p" + std::to_string(at), "${p" + std::to_string(at + 1) + step + "}");
    return body + property("p" + std::to_string(levels), "1") + "<link name=\"l${p0}\"/>\n";
}

bool renders(const std::string &body, const std::string &name)
{
    const outcome out = expand_body(body);
    return out.records.empty() && include_tree::renders_link(out.result, name);
}

}

TEST_CASE("a deferred conditional whose untaken branch names a refusing property renders", "[xacro][deferred]")
{
    const std::string both = property("r", "${1 / 0}") + property("q", "${3 + 4}");
    CHECK(renders(both + property("p", "${q if True else r}") + "<link name=\"l${p}\"/>\n", "l7"));
    CHECK(renders(both + property("p", "${r if False else q}") + "<link name=\"l${p}\"/>\n", "l7"));
}

TEST_CASE("a refusing chain three deferred properties deep logs one record, worded as pinned", "[xacro][deferred]")
{
    const outcome out = expand_body(property("c", "${1 / 0}") + property("b", "${c}") + property("a", "${b}") + "<link name=\"l${a}\"/>\n");
    REQUIRE_FALSE(out.result.has_value());
    REQUIRE(out.records.size() == 1);
    const heard &only = out.records.front();
    CHECK(only.lvl == meios::level::error);
    CHECK(only.code == meios::diagnostic_code::expression_error);
    CHECK(only.loc.line == 2);
    CHECK(only.message == "the divisor of '/' is zero when evaluating 'c' (defined at inline.xacro:2), read at inline.xacro:3"
                          " when evaluating 'b' (defined at inline.xacro:3), read at inline.xacro:4"
                          " when evaluating 'a' (defined at inline.xacro:4), read at inline.xacro:5");
    CHECK(out.result.error().message == only.message);
}

TEST_CASE("a bare deferred chain of eight and an arithmetic chain of four render", "[xacro][deferred]")
{
    CHECK(renders(chain(8, ""), "l1"));
    CHECK(renders(chain(4, " + 1"), "l5"));
}
