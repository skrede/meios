#include "eval_python_scope_fixture.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <cstddef>
#include <string_view>

using scope_probe::link;
using scope_probe::property;

namespace
{

bool both_render(std::string_view body, std::string_view name)
{
    const include_tree::tree held;
    return scope_probe::renders(scope_probe::load_with(held, body, scope_probe::python()), name) && scope_probe::renders(scope_probe::load_with(held, body, nullptr), name);
}

std::string bare_chain(std::size_t levels)
{
    std::string body;
    for(std::size_t at = 0; at < levels; ++at)
        body += property("p" + std::to_string(at), "${p" + std::to_string(at + 1) + "}");
    return body + property("p" + std::to_string(levels), "1") + link("l${p0}");
}

}

TEST_CASE("a deferred conditional whose untaken branch names a refusing property renders in both evaluators", "[eval_python][scope]")
{
    const std::string both = property("r", "${1 / 0}") + property("q", "${3 + 4}");
    CHECK(both_render(both + property("p", "${q if True else r}") + link("l${p}"), "l7"));
    CHECK(both_render(both + property("p", "${r if False else q}") + link("l${p}"), "l7"));
}

TEST_CASE("a bare deferred chain of eight renders in both evaluators", "[eval_python][scope]")
{
    CHECK(both_render(bare_chain(8), "l1"));
}
