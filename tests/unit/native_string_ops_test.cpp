#include "ceiling_probe.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <cstddef>
#include <utility>
#include <string_view>

namespace
{

ceiling::outcome once(std::string_view expression, const meios::evaluator_limits &ceilings = {})
{
    meios::detail::eval_session session(ceilings);
    return ceiling::evaluate(expression, session);
}

meios::evaluator_limits produced(std::size_t length)
{
    return meios::evaluator_limits{ 0, 0, 0, 0, 0, 0, 0, 0, 0, length };
}

void renders(const std::pair<std::string_view, std::string_view> (&cases)[6])
{
    for(const std::pair<std::string_view, std::string_view> &one : cases)
    {
        INFO("expression: " << one.first);
        const ceiling::outcome ran = once(one.first);
        CHECK_FALSE(ran.failed);
        CHECK(ran.rendered == one.second);
    }
}

}

TEST_CASE("a string repeats by an integer count written on either side", "[native][string_ops]")
{
    renders({ { "'ab' * 3", "ababab" }, { "3 * 'ab'", "ababab" }, { "'ab' * 0", "" },
              { "'ab' * -1", "" }, { "'ab' * True", "ab" }, { "False * 'ab'", "" } });
}

TEST_CASE("a repeated string joins the rest of the expression as text", "[native][string_ops]")
{
    renders({ { "('a' + 'b') * 2", "abab" }, { "'ab' * 2 + 'c'", "ababc" }, { "'é' * 2", "éé" },
              { "'' * 9223372036854775807", "" }, { "-1 * 'ab'", "" }, { "'ab' * 3 + 'c' * 0", "ababab" } });
}

TEST_CASE("a string repeated by a count that is not an integer refuses as an error, naming the count's kind", "[native][string_ops]")
{
    const std::pair<std::string_view, std::string_view> refused[] = {
        { "'ab' * 1.0", "real" }, { "'ab' * 'c'", "string" }, { "None * 'ab'", "null" }
    };
    for(const std::pair<std::string_view, std::string_view> &one : refused)
    {
        INFO("expression: " << one.first);
        const ceiling::outcome ran = once(one.first);
        CHECK(ran.kind == meios::eval_failure_kind::error);
        REQUIRE(ran.messages.size() == 1);
        CHECK(ran.messages.front().find("repeats only by an integer") != std::string::npos);
        CHECK(ran.messages.front().find(one.second) != std::string::npos);
        CHECK(ran.messages.front().find("use eval-python") == std::string::npos);
    }
}

TEST_CASE("a repetition count past 64 bits refuses even beside the empty string", "[native][string_ops]")
{
    for(std::string_view form : { "'' * 99999999999999999999", "'ab' * -99999999999999999999" })
    {
        INFO("expression: " << form);
        const ceiling::outcome ran = once(form);
        CHECK(ran.kind == meios::eval_failure_kind::error);
        REQUIRE(ran.messages.size() == 1);
        CHECK(ran.messages.front().find("past 64 bits") != std::string::npos);
    }
}

TEST_CASE("a repetition is charged its produced length before the string is built", "[native][string_ops]")
{
    CHECK(once("'ab' * 3", produced(6)).rendered == "ababab");
    CHECK(once("'ab' * 3", produced(5)).refused_on("string length"));
    CHECK(once("'x' * 2000000").refused_on("string length"));
    CHECK(once("'x' * 9223372036854775807").refused_on("string length"));
    CHECK(once("'abc' * 9223372036854775807").refused_on("string length"));
}

TEST_CASE("two strings order by their code points, in a chain too", "[native][string_ops]")
{
    renders({ { "'a' < 'b'", "True" }, { "'b' <= 'a'", "False" }, { "'abc' > 'ab'", "True" },
              { "'B' >= 'a'", "False" }, { "'é' > 'z'", "True" }, { "'a' < 'b' < 'c'", "True" } });
}

TEST_CASE("a string ordered against another kind refuses as an error, while equality still answers", "[native][string_ops]")
{
    for(std::string_view form : { "'a' < 1", "1 >= 'a'", "'a' > 1.5", "'a' <= True" })
    {
        INFO("expression: " << form);
        const ceiling::outcome ran = once(form);
        CHECK(ran.kind == meios::eval_failure_kind::error);
        REQUIRE(ran.messages.size() == 1);
        CHECK(ran.messages.front().find("use eval-python") == std::string::npos);
    }
    CHECK(once("'a' == 1").rendered == "False");
    CHECK(once("'a' != 1").rendered == "True");
}
