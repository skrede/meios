#include "eval_python_refusal_fixture.h"

#include <meios/eval/unrestricted_python_evaluator.h>

#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <string>
#include <string_view>

namespace
{

constexpr std::string_view frame_walk = "${[ (g := (f.f_back.f_back.f_globals['builtins'].eval('6*7') for _ in [1] for f in [g.gi_frame])), list(g) ][1][0]}";

std::string with_property(std::string_view name, std::string_view value, std::string_view inner)
{
    return span_document("<xacro:property name=\"" + std::string(name) + "\" value=\"" + std::string(value) + "\"/>" + std::string(inner));
}

outcome restricted(const std::string &document)
{
    return run(document, meios::eval_policy::fail, std::make_shared<meios::evaluator_handle>(meios::python_evaluator{}));
}

bool renders(const outcome &result, std::string_view text)
{
    return result.errors == 0 && result.expanded && result.expanded->document.find(text) != std::string::npos;
}

}

TEST_CASE("a property walking a generator's frame to the evaluator's own globals refuses with its line", "[eval_python][frame]")
{
    for(const char *read : {"${p + 0}", "${p}", "${'x' + str(p)}"})
    {
        INFO(read);
        const outcome got = restricted(with_property("p", frame_walk, read));
        CHECK_FALSE(got.expanded.has_value());
        CHECK(got.errors == 1);
        CHECK(says(got, "frame-attribute"));
        CHECK(got.line != 0);
    }
}

TEST_CASE("an attribute reaching a frame, code object, traceback, generator or coroutine refuses by its name", "[eval_python][frame]")
{
    const meios::eval_scope scope;
    for(const char *expr : {"a.gi_frame", "a.cr_frame", "a.ag_frame", "a.f_back", "a.f_globals", "a.co_code", "a.tb_frame"})
    {
        INFO(expr);
        const verdict got = refuse_of(expr, scope);
        REQUIRE(got.refused);
        CHECK(names(got, "frame-attribute"));
        CHECK(names(got, std::string_view(expr).substr(2)));
    }
}

TEST_CASE("a name or a mapping key spelled with a frame attribute's prefix still reads", "[eval_python][frame]")
{
    CHECK(renders(restricted(with_property("f_x", "3", "v${f_x}")), "v3"));
    CHECK(renders(restricted(with_property("co_x", "3", "v${co_x + 1}")), "v4"));
    CHECK(renders(restricted(with_property("m", "${dict(tb_y=2)}", "v${m['tb_y']}")), "v2"));
    CHECK(evaluate("dict(f_x=1)['f_x']", meios::eval_scope{}) == "1");
}

TEST_CASE("the unrestricted class still reads a generator's frame", "[eval_python][frame]")
{
    const auto unrestricted = std::make_shared<meios::evaluator_handle>(meios::unrestricted_python_evaluator{});
    const outcome got       = run(span_document("v${(x for x in [1]).gi_frame is not None}"), meios::eval_policy::fail, unrestricted);
    CHECK(renders(got, "vTrue"));
}
