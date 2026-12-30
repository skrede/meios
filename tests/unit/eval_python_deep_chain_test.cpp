#include "eval_python_scope_fixture.h"

#include "meios/xacro/deferred_read.h"
#include "meios/xacro/expand_context.h"
#include "meios/xacro/structural_detail.h"

#include "meios/detail/document_index.h"

#include <meios/xacro/budget.h>
#include <meios/xacro/include_options.h>
#include <meios/xacro/evaluator_limits.h>

#include <meios/diagnostic/diagnostic_code.h>

#include <catch2/catch_test_macros.hpp>

#include <pugixml.hpp>

#include <memory>
#include <string>
#include <vector>
#include <cstddef>
#include <utility>
#include <filesystem>
#include <functional>
#include <string_view>

using scope_probe::link;
using scope_probe::load;
using scope_probe::property;

namespace
{

struct heard
{
    heard() : errors(), warnings(0) {}

    void operator()(meios::level lvl, const std::string &message)
    {
        warnings += lvl == meios::level::warn ? 1 : 0;
        if(lvl == meios::level::error)
            errors.push_back(message);
    }

    void operator()(meios::level lvl, const meios::source_location &, const std::string &message)
    {
        (*this)(lvl, message);
    }

    void operator()(meios::level lvl, meios::diagnostic_code, const meios::source_location &, const std::string &message)
    {
        (*this)(lvl, message);
    }

    std::vector<std::string> errors;
    std::size_t warnings;
};

struct walked
{
    bool rendered;
    heard records;
    meios::evaluator_counters counters;
};

std::string chain(std::size_t levels, std::string_view close, std::string_view last, std::string_view read = "l${p0}")
{
    std::string body;
    for(std::size_t at = 0; at < levels; ++at)
        body += property("p" + std::to_string(at), "${p" + std::to_string(at + 1) + std::string(close) + "}");
    return body + property("p" + std::to_string(levels), last) + link(read);
}

// Property `at` of an arithmetic chain evaluates `extra` before it reads the next property.
std::string chain_with(std::size_t levels, std::size_t at, std::string_view extra)
{
    std::string body       = chain(levels, " + 1", "0");
    const std::string next = "p" + std::to_string(at + 1);
    const std::string from = property("p" + std::to_string(at), "${" + next + " + 1}");
    return body.replace(body.find(from), from.size(), property("p" + std::to_string(at), "${[" + std::string(extra) + ", " + next + " + 1][1]}"));
}

// expand() keeps its evaluator ceilings to itself, so a document is walked here the way it walks one, with the
// python backend and under a step ceiling of the case's own.
walked walk(const std::string &body, std::size_t step_ceiling)
{
    heard records;
    meios::log_sink_f log{std::ref(records)};
    meios::eval_scope scope;
    meios::source_stack sources{};
    const meios::expansion_limits bounds{};
    const meios::include_options includes{};
    const std::vector<std::filesystem::path> roots;
    meios::detail::expand_ctx ctx(scope, sources, bounds, includes, roots, meios::eval_policy::fail, scope_probe::python(), log);
    ctx.eval_limits = meios::evaluator_limits{0, 0, 0, 0, step_ceiling};
    const meios::detail::resolver_guard resolver(ctx);
    const std::string source = include_tree::robot(body);
    pugi::xml_document &doc  = ctx.park();
    doc.load_buffer(source.data(), source.size());
    ctx.origins.push_back(meios::detail::emit_origin{"inline.xacro", std::make_shared<meios::detail::document_index>(source)});
    pugi::xml_document result;
    bool ok = true;
    for(pugi::xml_node child : doc.children())
        ok = ok && meios::detail::process_node(ctx, child, result, "inline.xacro");
    return walked{ok && ctx.ok, records, ctx.session.counters};
}

}

TEST_CASE("a bare and an arithmetic chain of 164 render under the python backend", "[eval_python][scope]")
{
    CHECK(scope_probe::renders(load(chain(164, "", "1")), "l1"));
    CHECK(scope_probe::renders(load(chain(164, " + 1", "0")), "l164"));
    CHECK(scope_probe::renders(load(chain(164, " + 1", "0", "l${p0 + 1}")), "l165"));
}

TEST_CASE("a cycle through 200 properties read by the python backend refuses once, naming the whole cycle", "[eval_python][scope]")
{
    const scope_probe::loaded got = load(chain(199, " + 1", "${p0 + 1}"));
    REQUIRE(scope_probe::refuses_once(got, "the value of 'p0' depends on itself: p0 ("));
    CHECK(got.out.error().code == meios::diagnostic_code::xacro_structural_error);
    for(const char *step : {"p1 (", "p100 (", "p199 ("})
        CHECK(got.out.error().message.find(step) != std::string::npos);
}

TEST_CASE("a chain of 2 000 under a lowered step ceiling refuses as exhausted under the python backend", "[eval_python][scope]")
{
    const std::string body = chain(2'000, " + 1", "0");
    const walked lowered   = walk(body, 1'000);
    CHECK_FALSE(lowered.rendered);
    REQUIRE(lowered.records.errors.size() == 1);
    CHECK(lowered.records.errors.front().find("evaluation step ceiling") != std::string::npos);
    const walked defaults = walk(body, meios::default_step_ceiling);
    CHECK(defaults.rendered);
    CHECK(defaults.records.errors.empty());
}

TEST_CASE("the class that carries a refused read across the interpreter is out of an expression's reach", "[eval_python][scope]")
{
    REQUIRE(scope_probe::refuses_once(load(link("l${_ScopeReadFailed}")), "name '_ScopeReadFailed' is not defined"));
}

TEST_CASE("a warning raised inside a long chain under the python backend reaches the log once", "[eval_python][scope]")
{
    for(const auto &[levels, at] : {std::pair<std::size_t, std::size_t>{2, 1}, {40, 30}})
    {
        INFO(levels << " levels, the warning at p" << at);
        const walked got = walk(chain_with(levels, at, "xacro.warning('w')"), meios::default_step_ceiling);
        CHECK(got.rendered);
        CHECK(got.records.errors.empty());
        CHECK(got.records.warnings == 1);
    }
}

// Past the demand threshold each level is resolved at shallow depth, and an abandoned attempt gives back every charge
// but its steps, so a longer chain costs no more than a short one on any other counter.
TEST_CASE("a long chain under the python backend charges every counter but steps as a short chain does", "[eval_python][scope]")
{
    const meios::evaluator_counters shallow = walk(chain(2, " + 1", "0"), meios::default_step_ceiling).counters;
    const meios::evaluator_counters deep    = walk(chain(41, " + 1", "0"), meios::default_step_ceiling).counters;
    CHECK(deep.steps > shallow.steps);
    CHECK(deep.expression_depth == shallow.expression_depth);
    CHECK(deep.tokens == shallow.tokens);
    CHECK(deep.bytes == shallow.bytes);
    CHECK(deep.elements == shallow.elements);
    CHECK(deep.string_length == shallow.string_length);
    CHECK(deep.expression_tokens == shallow.expression_tokens);
}
