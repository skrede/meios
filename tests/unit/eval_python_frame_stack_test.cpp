#include "xacro_include_tree.h"
#include "eval_python_scope_fixture.h"

#include <pybind11/embed.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <cstddef>
#include <string_view>

using scope_probe::link;
using scope_probe::property;

namespace
{

// A frame is an expression's own when its globals are the scope mapping the evaluator builds; the evaluator's setup
// code is recognized by the guard function its globals hold.
constexpr const char *observer = R"(
def _setup_beneath(frame):
    below = frame.f_back
    while below is not None:
        if 'check_expression' in below.f_globals:
            return True
        below = below.f_back
    return False

def watch(frame, event, arg):
    if event == 'call' and type(frame.f_globals).__name__ == '_ScopeGlobals' and _setup_beneath(frame):
        seen.append(frame.f_code.co_name)

seen = []
)";

struct profile_installed
{
    explicit profile_installed(const pybind11::object &watch)
    {
        pybind11::module_::import("sys").attr("setprofile")(watch);
    }

    ~profile_installed()
    {
        PyEval_SetProfile(nullptr, nullptr);
    }
};

std::size_t setup_frames_beneath(const include_tree::tree &held, std::string_view body, std::string_view rendered)
{
    REQUIRE(scope_probe::renders(scope_probe::load(link("l${1}")), "l1"));
    pybind11::gil_scoped_acquire gil;
    pybind11::dict space;
    pybind11::exec(observer, space);
    scope_probe::loaded got = [&]
    {
        const profile_installed installed(space["watch"]);
        return scope_probe::load_with(held, body, scope_probe::python());
    }();
    CHECK(scope_probe::renders(got, rendered));
    return pybind11::len(space["seen"]);
}

std::string lazy_chain(std::string_view read)
{
    return property("c", "2") + property("b", "${c * 3}") + property("a", "${b + 1}") + link(read);
}

}

TEST_CASE("a property evaluated beneath a bare-name read runs above no frame of the evaluator's setup", "[eval_python][frame]")
{
    const include_tree::tree held;
    CHECK(setup_frames_beneath(held, lazy_chain("l${a}"), "l7") == 0);
    CHECK(setup_frames_beneath(held, lazy_chain("l${a + 0}"), "l7") == 0);
}

TEST_CASE("a namespace member evaluated beneath a dotted read runs above no frame of the evaluator's setup", "[eval_python][frame]")
{
    const include_tree::tree held;
    held.write("n.xacro", include_tree::robot(property("q", "2") + property("p", "${q + 1}")));
    CHECK(setup_frames_beneath(held, scope_probe::include_as("n.xacro", "n") + link("l${n.p}"), "l3") == 0);
    CHECK(setup_frames_beneath(held, scope_probe::include_as("n.xacro", "n") + link("l${n.p + 0}"), "l3") == 0);
}
