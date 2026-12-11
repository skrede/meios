#include "eval_python_fixture.h"

#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <string>
#include <string_view>

namespace
{

outcome expand_body(std::string_view body)
{
    const auto handle = std::make_shared<meios::evaluator_handle>(meios::python_evaluator{});
    return run(std::string(header) + std::string(body) + "</robot>", meios::eval_policy::fail, handle);
}

bool holds_no_control_byte(const std::string &document)
{
    for(char one : document)
        if(static_cast<unsigned char>(one) < 0x09)
            return false;
    return true;
}

bool renders(std::string_view body, std::string_view span)
{
    INFO(body);
    const outcome resolved = expand_body(body);
    REQUIRE(resolved.expanded.has_value());
    INFO(resolved.expanded->document);
    CHECK(holds_no_control_byte(resolved.expanded->document));
    return leaves(resolved, span);
}

}

TEST_CASE("a set bound to a property answers a membership test", "[eval_python][set]")
{
    const std::string_view declared[] = {
            R"(<xacro:property name="p" value="${python.set('a b'.split())}"/>)",
            R"(<xacro:property name="p" value="${python.set('a b'.split())}" lazy_eval="false"/>)",
    };
    for(const std::string_view one : declared)
    {
        const std::string bound(one);
        CHECK(renders(bound + R"(<l a="${'a' in p}" b="${len(p)}" c="${p == python.set(['b', 'a'])}"/>)", R"(a="True" b="2" c="True")"));
        CHECK(renders(bound + "<l>${sorted(p)}</l>", "<l>['a', 'b']</l>"));
        CHECK(renders(bound + "<l>${python.set(p) - python.set(['a'])}</l>", "<l>{'b'}</l>"));
    }
}

TEST_CASE("a macro parameter passed a set answers a membership test", "[eval_python][set]")
{
    const std::string_view body = R"(<xacro:macro name="m" params="s"><l a="${1 in s}" b="${2 in s}"/></xacro:macro><xacro:m s="${python.set([1])}"/>)";
    CHECK(renders(body, R"(a="True" b="False")"));
}

TEST_CASE("an empty set crosses as an empty set", "[eval_python][set]")
{
    CHECK(renders(R"(<xacro:property name="p" value="${python.set()}"/><l a="${len(p)}" b="${p}"/>)", R"x(a="0" b="set()")x"));
}

TEST_CASE("a set writes its display and keeps the kinds of its elements", "[eval_python][set]")
{
    CHECK(renders("<l>${set([1, 2])}</l>", "<l>{1, 2}</l>"));
    CHECK(renders("<l>a${python.set([1])}b</l>", "<l>a{1}b</l>"));
    const std::string bound = R"(<xacro:property name="p" value="${python.set([(1, 2), 1e999])}"/>)";
    CHECK(renders(bound + R"(<l a="${(1, 2) in p}" b="${1e999 in p}" c="${len(p)}"/>)", R"(a="True" b="True" c="2")"));
}
