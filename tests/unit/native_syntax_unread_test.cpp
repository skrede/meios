#include "syntax_probe.h"
#include "ceiling_probe.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <cstddef>
#include <string_view>

namespace
{

constexpr meios::eval_policy policies[] = { meios::eval_policy::fail, meios::eval_policy::warn, meios::eval_policy::skip };

// The attribute stands on the document's third line.
std::string on_third_line(std::string_view expression)
{
    return "\n\n<m v=\"${" + std::string(expression) + "}\"/>";
}

void refuses_on_third_line(std::string_view expression)
{
    for(meios::eval_policy policy : policies)
    {
        INFO("expression: " << expression << ", policy " << static_cast<int>(policy));
        const auto expanded = syntax_probe::load_under(on_third_line(expression), policy);
        REQUIRE_FALSE(expanded.has_value());
        CHECK(expanded.error().code == meios::diagnostic_code::expression_error);
        CHECK(expanded.error().loc.line == 3);
    }
}

void renders_two(std::string_view expression)
{
    INFO("expression: " << expression);
    const probe::outcome ran = probe::evaluate(expression);
    CHECK_FALSE(ran.failed);
    CHECK(ran.rendered == "2");
    CHECK(ran.messages.empty());
}

std::string long_tail(std::size_t terms)
{
    std::string text = "2 if True else a @ b";
    for(std::size_t at = 0; at < terms; ++at)
        text += " + b";
    return text;
}

}

TEST_CASE("malformed text past a character the evaluator does not read refuses at its line under every policy", "[native][syntax]")
{
    for(std::string_view expression : { "2 if True else (a @ b", "2 if True else a @ (b @ c", "2 if True else $",
                                        "2 if True else ?", "2 if True else `", "2 if True else a @ ~(1",
                                        "2 if True else {1: (2}", "2 if True else a @ b;", "2 if True else a @ !b",
                                        "2 if True else a @ b if c", "2 if True else a @ b else c",
                                        "2 if True else {a @ b if c: d}" })
        refuses_on_third_line(expression);
}

TEST_CASE("a malformed number refuses wherever it stands", "[native][syntax]")
{
    for(std::string_view expression : { "2 if True else 1e", "2 if True else 0x", "2 if True else 1_", "2 if True else 07",
                                        "2 if True else 1e+", "2 if True else (07)", "False and 1_", "True or 0b2",
                                        "2 if True else a @ 1e" })
        refuses_on_third_line(expression);
}

TEST_CASE("well-formed text past an unread character still renders", "[native][syntax]")
{
    for(std::string_view expression : { "2 if True else a @ b", "2 if True else {1: 2}", "2 if True else {1: (2)}",
                                        "2 if True else a @ b << 1", "2 if True else a @ (lambda x, y=1: x if y else 2)",
                                        "2 if True else a @ ('x' 'y')", "2 if True else a @ {**b}",
                                        "2 if True else a @ f(*b)", "2 if True else a @ (x for x in b)",
                                        "2 if True else a @ {x for x in b}", "2 if True else a @ {k: v for k, v in b}",
                                        "2 if True else a @ (y := 1)", "2 if True else a @ ...",
                                        "2 if True else a @ '$?'", "2 if True else a @ {'$': '?'}",
                                        "2 if True else a @ b'x'", "2 if True else a @ b[c if d else e:]",
                                        "2 if True else {a if b else c: d}",
                                        "2 if True else a @ [x for x in b if x if c]",
                                        "2 if True else a @ f'{'$'}'" })
        renders_two(expression);
}

TEST_CASE("a literal Python reads in a part nothing evaluates still renders", "[native][syntax]")
{
    for(std::string_view number : { "00", "0e0", "09.5", "1.", ".5", "1e5", "1E+5", "1_000", "0X1f", "0o17", "0b1",
                                    "1.5j", "1e999", "b'x'" })
        renders_two("2 if True else " + std::string(number));
    renders_two("2 if True else 0x" + std::string(4000, 'f'));
}

TEST_CASE("a bytes literal ends at its own closing quote, past an escaped one, wherever it stands", "[native][syntax]")
{
    for(std::string_view expression : { R"(2 if True else b'\'')", R"(2 if True else (a @ b'\''))",
                                        R"(2 if True else [b'a\'b', 1])", R"(2 if True else rb'\'')",
                                        R"(2 if True else a @ rb'\'')", R"(2 if True else b"it\"s")",
                                        R"(2 if True else br'a\'b')", R"(2 if True else b'a\\')" })
        renders_two(expression);
    for(std::string_view expression : { R"(b'x\'y')", R"(rb'\'')", R"(2 if True else b'a\'b' (1])",
                                        R"(2 if True else [b'a\'b', (1])" })
        refuses_on_third_line(expression);
    for(std::string_view literal : { R"(b'x\'y')", R"(rb'\'')" })
    {
        const probe::outcome ran = probe::evaluate(literal);
        REQUIRE(ran.messages.size() == 1);
        CHECK(ran.messages.front().find("the bytes literal " + std::string(literal) + " has no text form")
              != std::string::npos);
    }
}

TEST_CASE("a line break or a continuation past an unread character reads as Python reads it", "[native][syntax]")
{
    for(std::string_view expression : { "2 if True else a @\n b", "2 if True else a @ \\ b" })
    {
        INFO("expression: " << expression);
        const probe::outcome ran = probe::evaluate(expression);
        CHECK(ran.failed);
        CHECK(ran.kind == meios::eval_failure_kind::error);
    }
    renders_two("2 if True else a @ \\\n b");
    renders_two("2 if True else a @ \\\r\n b");
    renders_two("2 if True else {1:\n 2}");
}

TEST_CASE("the text past an unread character is charged against the token ceiling", "[native][syntax]")
{
    const meios::evaluator_limits bounded{ 0, 0, 0, 0, 0, 0, 0, 0, 16 };
    meios::detail::eval_session session(bounded);
    CHECK(ceiling::evaluate(long_tail(40), session).refused_on("expression token"));

    const meios::evaluator_limits roomy{ 0, 0, 0, 0, 0, 0, 0, 0, 100 };
    meios::detail::eval_session ample(roomy);
    CHECK(ceiling::evaluate(long_tail(40), ample).rendered == "2");
}

// Both are accepted divergences from CPython, which refuses each: a construct only Python reads answers first, and
// operator placement past an unread character is not judged.
TEST_CASE("an accepted divergence: text only Python reads, or an operator out of place past an unread character, is left as before", "[native][syntax]")
{
    const probe::outcome doubled = probe::evaluate("2 if True else a @ @ b");
    CHECK_FALSE(doubled.failed);
    CHECK(doubled.rendered == "2");

    const auto strict = syntax_probe::load_under(on_third_line("lambda: (1]"), meios::eval_policy::fail);
    REQUIRE_FALSE(strict.has_value());
    CHECK(strict.error().code == meios::diagnostic_code::unsupported_expression);
    for(meios::eval_policy policy : { meios::eval_policy::warn, meios::eval_policy::skip })
    {
        const auto expanded = syntax_probe::load_under(on_third_line("lambda: (1]"), policy);
        REQUIRE(expanded.has_value());
        CHECK(expanded->document.find("v=\"${lambda: (1]}\"") != std::string::npos);
    }
}
