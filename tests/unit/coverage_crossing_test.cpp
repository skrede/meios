#include "coverage_matrix.h"
#include "coverage_sources.h"

#include "meios/xacro/eval_scope.h"
#include "meios/xacro/core_evaluator.h"
#include "meios/xacro/eval_failure_kind.h"

#include "meios/diagnostic/level.h"
#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/source_location.h"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <string>
#include <vector>
#include <cstddef>
#include <fstream>
#include <iterator>
#include <optional>
#include <functional>
#include <string_view>

namespace
{

struct recorder
{
    std::vector<std::string> errors;

    void operator()(meios::level lvl, const std::string &message)
    {
        if(lvl == meios::level::error)
            errors.push_back(message);
    }

    void operator()(meios::level lvl, const meios::source_location &, const std::string &message)
    {
        (*this)(lvl, message);
    }
};

struct refusal_phrase
{
    std::string_view axis;
    std::string_view phrase;
};

// A refusal names its axis in prose, not by the member name the axis file uses.
constexpr std::array<refusal_phrase, 2> refusal_phrases{ { { "string_length", "string length" },
                                                          { "elements", "collection element" } } };

std::optional<std::string_view> phrase_of(std::string_view axis)
{
    for(const refusal_phrase &one : refusal_phrases)
        if(one.axis == axis)
            return one.phrase;
    return std::nullopt;
}

std::string bytes_of(const std::string &relative)
{
    std::ifstream in(coverage::in_repository(relative), std::ios::binary);
    return { std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>() };
}

bool refused_on(std::string_view expression, std::string_view phrase)
{
    recorder heard;
    meios::log_sink_f sink{ std::ref(heard) };
    const meios::eval_scope scope;
    meios::core_evaluator evaluator;
    evaluator.eval(expression, scope, sink);
    const std::string named = "the evaluator's " + std::string(phrase) + " ceiling";
    return evaluator.failed() && evaluator.failure_kind() == meios::eval_failure_kind::exhausted
        && heard.errors.size() == 1 && heard.errors.front().find(named) != std::string::npos;
}

std::size_t crossings(const std::string &evidence, std::string_view phrase)
{
    std::size_t refused = 0;
    for(const std::string &word : coverage::words_of(evidence))
    {
        const std::string seed = coverage::cited_by(word).path;
        if(!seed.starts_with("tests/fuzz/corpus/evaluator/"))
            continue;
        UNSCOPED_INFO("cited seed: " << seed);
        if(refused_on(bytes_of(seed), phrase))
            ++refused;
    }
    return refused;
}

}

TEST_CASE("every evaluator axis the axis file records as crossed is crossed by a committed seed it cites",
          "[coverage]")
{
    const std::vector<oracle::row> rows = coverage::load_coverage("limit_axes.tsv");
    std::size_t crossed = 0;
    for(std::size_t at = 1; at < rows.size(); ++at)
    {
        const std::vector<std::string> &row = rows[at].fields;
        REQUIRE(row.size() == 5);
        if(row[0] != "evaluator" || row[3] != "crossed")
            continue;
        INFO("axis: " << row[1]);
        const std::optional<std::string_view> phrase = phrase_of(row[1]);
        REQUIRE(phrase.has_value());
        CHECK(crossings(row[4], *phrase) > 0);
        ++crossed;
    }
    CHECK(crossed > 0);
}
