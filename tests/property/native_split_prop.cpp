#include <meios/xacro.h>

#include <rapidcheck.h>
#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <sstream>
#include <string_view>

namespace
{

std::string text_of(std::string_view alphabet)
{
    return *rc::gen::container<std::string>(rc::gen::elementOf(std::string(alphabet)));
}

meios::value split_of(const std::string &expression)
{
    meios::core_evaluator evaluator;
    const meios::eval_scope scope;
    meios::log_sink sink;
    const meios::value result = evaluator.eval(expression, scope, sink);
    RC_ASSERT_FALSE(evaluator.failed());
    RC_ASSERT(result.kind() == meios::value_kind::sequence);
    return result;
}

std::string joined(const meios::value &fields, std::string_view separator)
{
    std::string out;
    for(std::size_t at = 0; at < fields.size(); ++at)
        out += (at == 0 ? "" : std::string(separator)) + fields.at(at)->text().value_or("<not text>");
    return out;
}

// The words of an ASCII text joined by one space: the reference the whitespace split must reach.
std::string collapsed(const std::string &text)
{
    std::istringstream words(text);
    std::string out;
    for(std::string word; words >> word;)
        out += (out.empty() ? "" : " ") + word;
    return out;
}

void check_counted_split()
{
    const std::string separator = *rc::gen::elementOf(std::vector<std::string>{",", " ", "--", "ab"});
    const std::string text = text_of("ab ,-");
    const std::int32_t count = *rc::gen::inRange<std::int32_t>(0, 8);
    const meios::value fields = split_of("'" + text + "'.split('" + separator + "', " + std::to_string(count) + ")");
    RC_TAG(fields.size() == static_cast<std::size_t>(count) + 1 ? "count reached" : "count not reached");
    RC_ASSERT(fields.size() <= static_cast<std::size_t>(count) + 1);
    RC_ASSERT(joined(fields, separator) == text);
}

void check_whitespace_split()
{
    const std::string text = text_of("ab \t");
    const meios::value fields = split_of("'" + text + "'.split()");
    for(std::size_t at = 0; at < fields.size(); ++at)
    {
        const std::string field = fields.at(at)->text().value_or(" ");
        RC_ASSERT_FALSE(field.empty());
        RC_ASSERT(field.find_first_of(" \t") == std::string::npos);
    }
    RC_ASSERT(joined(fields, " ") == collapsed(text));
}

}

TEST_CASE("a split's fields rejoin to its text, bounded by the count", "[native][property][split]")
{
    REQUIRE(rc::check("a counted split yields at most one field more than the count and rejoins to its text", check_counted_split));
    REQUIRE(rc::check("a whitespace split yields the text's words and nothing else", check_whitespace_split));
}
