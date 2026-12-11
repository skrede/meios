#include "eval_python_scope_fixture.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <string_view>

using scope_probe::include_as;
using scope_probe::link;
using scope_probe::load;
using scope_probe::property;
using scope_probe::renders;

namespace
{

bool fails_without(const scope_probe::loaded &got, std::string_view rule)
{
    return !got.out.has_value() && got.out.error().message.find(rule) == std::string::npos;
}

std::string guarded(std::string_view condition, std::string_view tag = "if")
{
    const std::string element = "xacro:" + std::string(tag);
    return "<" + element + " value=\"" + std::string(condition) + "\">" + link("t") + "</" + element + ">" + link("f");
}

bool takes_branch(const scope_probe::loaded &got)
{
    return renders(got, "f") && renders(got, "t");
}

bool skips_branch(const scope_probe::loaded &got)
{
    return renders(got, "f") && !include_tree::renders_link(got.out, "t");
}

void write_spaces(const include_tree::tree &held)
{
    held.write("w.xacro", include_tree::robot(property("w", "7")));
    held.write("m.xacro", include_tree::robot("<xacro:macro name=\"mm\">" + link("mm") + "</xacro:macro>"));
}

}

TEST_CASE("the python namespace calls a builtin by its xacro name", "[eval_python][globals]")
{
    REQUIRE(renders(load(link("l${python.len('ab')}")), "l2"));
    REQUIRE(renders(load(link("l${python.abs(-1)}")), "l1"));
    REQUIRE(renders(load(link("l${python.isinstance(1, int)}")), "lTrue"));
}

TEST_CASE("map is bound bare and a map object fails only where Python fails it", "[eval_python][globals]")
{
    REQUIRE(renders(load(link("l${list(map(int, ['1', '2']))[1]}")), "l2"));
    REQUIRE(fails_without(load(link("l${map(int, ['1'])[0]}")), "non-allowlisted-builtin"));
}

TEST_CASE("sorted and range stay bound bare", "[eval_python][globals]")
{
    REQUIRE(renders(load(link("l${sorted([2, 1])[0]}")), "l1"));
    REQUIRE(renders(load(link("l${range(3)[2]}")), "l2"));
}

TEST_CASE("the math namespace reads a constant and calls a function", "[eval_python][globals]")
{
    REQUIRE(renders(load(link("l${math.pi}")), "l3.141592653589793"));
    REQUIRE(renders(load(link("l${math.floor(2.5)}")), "l2"));
}

TEST_CASE("python.type answers the type of one argument and refuses any other arity", "[eval_python][globals]")
{
    REQUIRE(renders(load(link("l${python.type(1) == int}")), "lTrue"));
    REQUIRE(fails_without(load(link("l${python.type('X', (), {})}")), "non-allowlisted-builtin"));
    REQUIRE_FALSE(load(link("l${python.type()}")).out.has_value());
}

TEST_CASE("python.type refuses the type of a class, which is the metaclass", "[eval_python][globals]")
{
    REQUIRE(scope_probe::refuses(load(link("l${python.type(int) is None}")), "never of a class"));
    REQUIRE(scope_probe::refuses(load(link("l${python.type(python.type(1))('X', (), {'v': 2}).v}")), "never of a class"));
    REQUIRE(scope_probe::refuses(load(link("l${python.type(python.type(1).mro()[-1]) is None}")), "never of a class"));
}

TEST_CASE("vars is bound nowhere and bare type stays withheld", "[eval_python][globals]")
{
    REQUIRE_FALSE(load(link("l${python.vars(1)}")).out.has_value());
    REQUIRE(scope_probe::refuses(load(link("l${vars(1)}")), "non-allowlisted-builtin: vars"));
    REQUIRE(scope_probe::refuses(load(link("l${type(1)}")), "non-allowlisted-builtin: type"));
}

TEST_CASE("a dunder read through a global namespace refuses under the guard", "[eval_python][globals]")
{
    REQUIRE(scope_probe::refuses(load(link("l${python.__dict__}")), "dunder-identifier"));
    REQUIRE(scope_probe::refuses(load(link("l${python.type(1).__subclasses__()}")), "dunder-identifier"));
    REQUIRE(scope_probe::refuses(load(link("l${math.floor.__self__}")), "dunder-identifier"));
}

TEST_CASE("a global namespace is an object, not a container, and is true", "[eval_python][globals]")
{
    REQUIRE_FALSE(load(link("l${math}")).out.has_value());
    REQUIRE(renders(load(link("${'a' if math else 'b'}")), "a"));
    for(const char *head : {"math", "python", "xacro"})
    {
        DYNAMIC_SECTION(head)
        {
            REQUIRE(takes_branch(load(guarded("${" + std::string(head) + "}"))));
        }
    }
}

TEST_CASE("an include namespace is true when it binds a property", "[eval_python][globals]")
{
    const include_tree::tree held;
    write_spaces(held);
    const std::string read = link("${'a' if n else 'b'}");
    REQUIRE(renders(scope_probe::load_with(held, include_as("w.xacro", "n") + read, scope_probe::python()), "a"));
    REQUIRE(renders(scope_probe::load_with(held, include_as("m.xacro", "n") + read, scope_probe::python()), "b"));
}

TEST_CASE("a whole condition over an include namespace takes its truth", "[eval_python][globals]")
{
    const include_tree::tree held;
    write_spaces(held);
    REQUIRE(takes_branch(scope_probe::load_with(held, include_as("w.xacro", "n") + guarded("${n}"), scope_probe::python())));
    REQUIRE(skips_branch(scope_probe::load_with(held, include_as("m.xacro", "n") + guarded("${n}"), scope_probe::python())));
    REQUIRE(skips_branch(scope_probe::load_with(held, include_as("w.xacro", "n") + guarded("${n}", "unless"), scope_probe::python())));
    REQUIRE(takes_branch(scope_probe::load_with(held, include_as("m.xacro", "n") + guarded("${n}", "unless"), scope_probe::python())));
}

TEST_CASE("a whole condition over a nested include namespace takes its truth", "[eval_python][globals]")
{
    const include_tree::tree held;
    write_spaces(held);
    held.write("o.xacro", include_tree::robot(include_as("m.xacro", "i")));
    held.write("p.xacro", include_tree::robot(include_as("w.xacro", "i")));
    REQUIRE(skips_branch(scope_probe::load_with(held, include_as("o.xacro", "o") + guarded("${o.i}"), scope_probe::python())));
    REQUIRE(takes_branch(scope_probe::load_with(held, include_as("p.xacro", "o") + guarded("${o.i}"), scope_probe::python())));
    REQUIRE(takes_branch(scope_probe::load_with(held, include_as("o.xacro", "o") + guarded("${o.i}", "unless"), scope_probe::python())));
    REQUIRE(skips_branch(scope_probe::load_with(held, include_as("p.xacro", "o") + guarded("${o.i}", "unless"), scope_probe::python())));
}
