#include "string_probe.h"
#include "ceiling_probe.h"
#include "native_expression_fixture.h"

#include <meios/xacro.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <string_view>
#include <initializer_list>

namespace
{

using pairing = std::pair<std::string_view, std::string_view>;

void require_renders(std::initializer_list<std::string_view> expressions, std::string_view rendered)
{
    for(const std::string_view one : expressions)
    {
        INFO("expression: " << one);
        const strings::outcome ran = strings::evaluate(std::string(one));
        CHECK_FALSE(ran.failed);
        CHECK(ran.rendered == rendered);
    }
}

void require_refuses(meios::eval_failure_kind kind, std::initializer_list<pairing> cases)
{
    for(const pairing &one : cases)
    {
        INFO("expression: " << one.first);
        const strings::outcome ran = strings::evaluate(std::string(one.first));
        CHECK(ran.failed);
        CHECK(ran.kind == kind);
        REQUIRE(ran.messages.size() == 1);
        CHECK(ran.messages.front().find(one.second) != std::string::npos);
    }
}

void require_agrees(std::string_view a, std::string_view b)
{
    const std::string left(a);
    const std::string right(b);
    INFO("pair: " << left << " and " << right);
    const strings::outcome equal = strings::evaluate(left + " == " + right);
    const strings::outcome unequal = strings::evaluate(left + " != " + right);
    const strings::outcome member = strings::evaluate(left + " in [" + right + "]");
    CHECK_FALSE(equal.failed);
    CHECK_FALSE(unequal.failed);
    CHECK_FALSE(member.failed);
    CHECK(equal.rendered == member.rendered);
    CHECK(equal.rendered != unequal.rendered);
}

meios::value doubled(std::size_t levels)
{
    meios::value inner = meios::value::make_sequence({meios::value{std::int64_t{0}}});
    for(std::size_t at = 0; at < levels; ++at)
        inner = meios::value::make_sequence({inner, inner});
    return inner;
}

}

TEST_CASE("two containers are equal when their contents are", "[native][list]")
{
    require_renders({"[1, [2]] == [1.0, [2]]", "dict(a=1) != dict(a=2)", "[] == []", "dict() == dict()", "[1] == [1] == [True]", "dict(a=[1]) == dict(a=[1.0])"}, "True");
    require_renders({"dict(a=1, b=2) == dict(b=2, a=1)", "[1, 2] != [2, 1]", "[1] != [1, 1]", "dict(a=1) != dict(b=1)"}, "True");
    require_renders({"[1, 2] == [2, 1]", "[1] == [1, 1]", "[1, [2]] != [1.0, [2]]", "dict(a=1) == dict(a=2)", "[1] == [1] == [2]", "[1] == [2] == [2]"}, "False");
}

TEST_CASE("a container is unequal to a value of another kind", "[native][list]")
{
    require_renders({"[1] == 1", "1 == [1]", "[1] == 'a'", "'a' == [1]", "[] == None", "[] == dict()", "[] == ''", "[] == False", "dict(a=1) == 1.5", "[1] == 10**30"}, "False");
    require_renders({"[1] != 1", "1 != [1]", "[1] != 'a'", "'a' != [1]", "[] != None", "[] != dict()", "[] != ''", "[] != False", "dict(a=1) != 1.5", "[1] != 10**30"}, "True");
}

TEST_CASE("a loaded container equals an authored one with the same contents", "[native][list]")
{
    require_renders({"loaded == [1, 2]", "[1, 2] == loaded", "table == dict(base=1)", "dict(base=1) == table", "'a b'.split() == ['a', 'b']"}, "True");
    require_renders({"loaded == [2, 1]", "loaded != [1, 2]", "table == loaded"}, "False");
    CHECK(native_expression_test::evaluate("sec_mesh_files == 1").rendered == "False");
}

TEST_CASE("equality and membership agree for every pair of kinds", "[native][list]")
{
    const std::string_view kinds[] = {"0", "1", "1.0", "0.5", "10**30", "True", "False", "None", "''", "'a'", "[]", "[1]", "[True]",
                                      "['a']", "[[1]]", "dict()", "dict(a=1)", "dict(a=1.0)", "loaded"};
    for(const std::string_view a : kinds)
        for(const std::string_view b : kinds)
            require_agrees(a, b);
}

// Python's containers ask whether two elements are one object before comparing them, so it answers the first three True.
TEST_CASE("a not-a-number is unequal to itself inside a container too", "[native][list]")
{
    require_renders({"nan in [nan]", "[nan] == [nan]", "dict(a=nan) == dict(a=nan)", "nan == nan"}, "False");
}

TEST_CASE("an ordering of two lists is left to Python, and one Python refuses is an error", "[native][list]")
{
    require_refuses(meios::eval_failure_kind::unsupported, {{"[1] < [2]", "order"}, {"[1] <= [1]", "order"}, {"[] > []", "order"}, {"loaded >= [1]", "eval-python"}});
    require_refuses(meios::eval_failure_kind::error,
                    {{"dict(a=1) < dict(a=2)", "two mappings"}, {"[1] < dict(a=1)", "a sequence and a mapping"}, {"1 > [1]", "an integer and a sequence"}});
    require_refuses(meios::eval_failure_kind::error, {{"[1] < 2", ""}, {"[1] < None", ""}, {"None >= [1]", ""}, {"[1] < 'a'", "ordering comparison against a string"}});
}

// Python reads `a == b in c` as `a == b and b in c`, so answering the membership with the comparison's own result would
// be a different test.
TEST_CASE("a membership test in a list refuses inside a chain of comparisons", "[native][list]")
{
    require_refuses(meios::eval_failure_kind::unsupported,
                    {{"2 == 2 in [2]", "chain"}, {"1 in [1] in [[1]]", "chain"}, {"1 < 2 in [2]", "chain"}, {"[2] == [2] in [True]", "chain"}, {"1 not in [2] in [[2]]", "chain"},
                     {"1 in [1] not in [[2]]", "chain"}, {"2 is None in [None]", "chain"}, {"2 is not None in [None]", "chain"},
                     {"not 2 == 2 in [2]", "chain"}, {"2 in [2] == [2]", "membership"}});
    require_renders({"(2 == 2) in [True]", "(1 in [1]) in [True]", "1 == 1 and 2 in [2]", "0 == 1 or 2 in [2]", "not 1 in [2]",
                     "2 in [2] if 1 == 1 else 3", "2 if 1 == 2 else 2 in [2]"}, "True");
    require_renders({"[1 == 2, 2 in [2]][1]", "dict(a=1 == 2, b=2 in [2])['b']", "[1, 2 == 2][1] in [True]", "1 + [1, 2][0] in [(1 == 1) + 1]"}, "True");
}

TEST_CASE("two lists that double at each of thirty levels refuse when compared, under every policy", "[native][list]")
{
    const meios::evaluator_limits lowered{0, 0, 0, 0, 100'000};
    meios::eval_scope scope;
    scope.set("a", doubled(30));
    scope.set("b", doubled(30));
    for(const meios::eval_policy policy : {meios::eval_policy::fail, meios::eval_policy::warn, meios::eval_policy::skip})
        for(const char *asked : {"${a == b}", "${a != b}"})
        {
            meios::detail::eval_session session(lowered);
            const ceiling::resolved out = ceiling::substitute(asked, policy, session, scope);
            CHECK_FALSE(out.survived);
            REQUIRE(out.messages.size() == 1);
            CHECK(out.messages.front().find("evaluation step") != std::string::npos);
        }
}

TEST_CASE("an ordering of two lists leaves its span as written under the skip policy", "[native][list]")
{
    const meios::evaluator_limits defaults;
    meios::detail::eval_session session(defaults);
    const ceiling::resolved out = ceiling::substitute("${[1] < [2]}", meios::eval_policy::skip, session);

    CHECK(out.survived);
    CHECK(out.text == "${[1] < [2]}");
}
