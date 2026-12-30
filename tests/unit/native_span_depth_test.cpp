#include "ceiling_probe.h"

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
#include <filesystem>
#include <functional>

using ceiling::load;
using ceiling::loaded;
using ceiling::resolve;
using ceiling::admitted;

namespace
{

struct walked
{
    bool rendered;
    std::vector<std::string> errors;
    meios::evaluator_counters counters;
};

// expand() keeps its evaluator ceilings to itself, so a document is walked here the way it walks one, under a step
// ceiling of the case's own.
walked walk(const std::string &source, std::size_t step_ceiling)
{
    ceiling::recorder heard;
    meios::log_sink_f log{std::ref(heard)};
    meios::eval_scope scope;
    meios::source_stack sources{};
    const meios::expansion_limits bounds{};
    const meios::include_options includes{};
    const std::vector<std::filesystem::path> roots;
    meios::detail::expand_ctx ctx(scope, sources, bounds, includes, roots, meios::eval_policy::fail, {}, log);
    ctx.eval_limits = meios::evaluator_limits{0, 0, 0, 0, step_ceiling};
    const meios::detail::resolver_guard resolver(ctx);
    pugi::xml_document &doc = ctx.park();
    doc.load_buffer(source.data(), source.size());
    ctx.origins.push_back(meios::detail::emit_origin{"inline.xacro", std::make_shared<meios::detail::document_index>(source)});
    pugi::xml_document result;
    bool ok = true;
    for(pugi::xml_node child : doc.children())
        ok = ok && meios::detail::process_node(ctx, child, result, "inline.xacro");
    return walked{ok && ctx.ok, heard.messages, ctx.session.counters};
}

std::size_t tokens(std::size_t levels)
{
    return walk(ceiling::deferred_chain(levels, "", " + 1"), meios::default_step_ceiling).counters.tokens;
}

}

// A command ends at its first closing parenthesis, so however deep the input the outermost level
// refuses on the command left open inside it.
TEST_CASE("an argument command written inside another refuses at its first level", "[native][depth]")
{
    const ceiling::resolved deep = resolve(ceiling::nested_arguments(20'000));

    CHECK_FALSE(deep.survived);
    REQUIRE(deep.messages.size() == 1);
    CHECK(deep.messages.front().find("a command's text holds '$('") != std::string::npos);
}

TEST_CASE("nested expression spans refuse one level past what the ceiling admits", "[native][depth]")
{
    const std::size_t most = admitted(meios::detail::nested_scan_cost);

    CHECK(resolve(ceiling::nested_expressions(most)).survived);
    CHECK_FALSE(resolve(ceiling::nested_expressions(most + 1)).survived);
}

// Each level is released by the unwind that abandons it, so spans written side by side cost what
// one of them costs rather than accumulating across the whole attribute.
TEST_CASE("sibling spans do not accumulate against the nesting ceiling", "[native][depth]")
{
    std::string side_by_side;
    for(std::size_t at = 0; at < 200; ++at)
        side_by_side += ceiling::nested_expressions(1) + " ";

    CHECK(resolve(side_by_side).survived);
}

TEST_CASE("a chain of deferred reads renders past the levels the depth ceiling admits nested", "[native][depth]")
{
    const std::size_t most = admitted(meios::detail::deferred_read_cost);

    CHECK(load(ceiling::deferred_chain(most)).rendered);
    CHECK(load(ceiling::deferred_chain(most + 1)).rendered);
    CHECK(load(ceiling::deferred_chain(most * 30)).rendered);
}

TEST_CASE("a circular definition refuses as circular rather than on the depth ceiling", "[native][depth]")
{
    const loaded cycle = load("<robot name=\"r\" xmlns:xacro=\"http://www.ros.org/wiki/xacro\">\n"
                              "<xacro:property name=\"a\" value=\"${b}\"/>\n"
                              "<xacro:property name=\"b\" value=\"${a}\"/>\n"
                              "<link name=\"${a}\"/>\n</robot>");

    CHECK_FALSE(cycle.rendered);
    CHECK(cycle.refused == meios::diagnostic_code::xacro_structural_error);
    CHECK(cycle.errors == 1);
}

TEST_CASE("a chain of 2 000 deferred reads refuses as exhausted under a lowered step ceiling, and renders under the default", "[native][depth]")
{
    const std::string chain = ceiling::deferred_chain(2'000);
    const walked lowered = walk(chain, 1'000);
    CHECK_FALSE(lowered.rendered);
    REQUIRE(lowered.errors.size() == 1);
    CHECK(lowered.errors.front().find("evaluation step ceiling") != std::string::npos);
    const walked defaults = walk(chain, meios::default_step_ceiling);
    CHECK(defaults.rendered);
    CHECK(defaults.errors.empty());
    CHECK(defaults.counters.steps > 1'000);
}

// An abandoned attempt gives back every charge but its steps, so each level costs the same on either side of the depth
// past which a chain is resolved on demand.
TEST_CASE("a chain resolved on demand charges every counter but steps as one pass would", "[native][depth]")
{
    const std::size_t shallow = tokens(3) - tokens(2);
    CHECK(shallow > 0);
    CHECK(tokens(41) - tokens(40) == shallow);
    CHECK(tokens(40) - tokens(2) == 38 * shallow);
}
