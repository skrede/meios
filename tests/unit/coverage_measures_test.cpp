#include "coverage_matrix.h"
#include "coverage_sources.h"

#include "meios/xacro/budget.h"
#include "meios/xacro/evaluator_limits.h"

#include <catch2/catch_test_macros.hpp>

#include <cctype>
#include <limits>
#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <filesystem>
#include <string_view>

namespace
{

// The sanitizer workflow's campaign mutates only from the evaluator seeds of at most this many bytes.
constexpr std::uintmax_t campaign_seed_bound = 4096;

struct ceiling
{
    std::string_view axis;
    std::uint64_t value;
};

std::vector<ceiling> evaluator_ceilings()
{
    const meios::evaluator_limits limits;
    return { { "yaml_nodes", limits.yaml_nodes },
             { "yaml_depth", limits.yaml_depth },
             { "bytes", limits.bytes },
             { "tokens", limits.tokens },
             { "steps", limits.steps },
             { "expression_depth", limits.expression_depth },
             { "alias_expansion", limits.alias_expansion },
             { "numeric_magnitude", limits.numeric_magnitude },
             { "expression_tokens", limits.expression_tokens },
             { "string_length", limits.string_length },
             { "elements", limits.elements } };
}

std::vector<ceiling> expansion_ceilings()
{
    const meios::expansion_limits limits;
    return { { "work", limits.work },
             { "output_nodes", limits.output_nodes },
             { "depth", limits.depth } };
}

std::optional<std::uint64_t> declared_default(std::string_view axis)
{
    for(const std::vector<ceiling> &declared : { evaluator_ceilings(), expansion_ceilings() })
        for(const ceiling &one : declared)
            if(one.axis == axis)
                return one.value;
    return std::nullopt;
}

std::size_t digit_run(std::string_view text, std::size_t from)
{
    std::size_t at = from;
    while(at < text.size() && std::isdigit(static_cast<unsigned char>(text[at])) != 0)
        ++at;
    return at - from;
}

std::optional<std::uint64_t> grouped_number(std::string_view text)
{
    std::size_t at = digit_run(text, 0);
    if(at == 0)
        return std::nullopt;
    std::string digits(text.substr(0, at));
    while(at < text.size() && text[at] == ' ' && digit_run(text, at + 1) == 3)
    {
        digits += text.substr(at + 1, 3);
        at += 4;
    }
    return std::stoull(digits);
}

std::vector<std::optional<std::uint64_t>> quoted_after(std::string_view text,
                                                       std::string_view lead)
{
    std::vector<std::optional<std::uint64_t>> quoted;
    for(std::size_t at = text.find(lead); at != std::string_view::npos;
        at = text.find(lead, at + 1))
        quoted.push_back(grouped_number(text.substr(at + lead.size())));
    return quoted;
}

std::uint64_t seeds_within(std::uintmax_t bound)
{
    std::uint64_t counted = 0;
    for(const std::filesystem::directory_entry &entry : std::filesystem::directory_iterator{
            coverage::in_repository("tests/fuzz/corpus/evaluator") })
        if(entry.is_regular_file() && entry.file_size() <= bound)
            ++counted;
    return counted;
}

bool reaches_its_ceiling(const std::string &reach)
{
    return reach == "crossed" || reach == "charged";
}

std::size_t quotes_held(const std::vector<oracle::row> &rows, std::string_view lead,
                        std::uint64_t counted)
{
    std::size_t held = 0;
    for(std::size_t at = 1; at < rows.size(); ++at)
        for(const std::string &cell : rows[at].fields)
            for(const std::optional<std::uint64_t> &quoted : quoted_after(cell, lead))
            {
                INFO(lead << " in: " << cell);
                CHECK(quoted.value_or(0) == counted);
                ++held;
            }
    return held;
}

}

TEST_CASE("every ceiling the axis file quotes is the default its aggregate declares", "[coverage]")
{
    const std::vector<oracle::row> rows = coverage::load_coverage("limit_axes.tsv");
    for(std::size_t at = 1; at < rows.size(); ++at)
    {
        const std::vector<std::string> &row = rows[at].fields;
        REQUIRE(row.size() == 5);
        INFO("axis: " << row[1] << ": " << row[4]);
        const std::optional<std::uint64_t> declared = declared_default(row[1]);
        REQUIRE(declared.has_value());
        const std::vector<std::optional<std::uint64_t>> quotes = quoted_after(row[4], "ceiling of ");
        if(reaches_its_ceiling(row[3]))
            CHECK_FALSE(quotes.empty());
        for(const std::optional<std::uint64_t> &quoted : quotes)
        {
            CHECK(quoted.has_value());
            CHECK(quoted.value_or(0) == *declared);
        }
    }
}

TEST_CASE("every evaluator seed count either artifact quotes is the count the committed corpus holds",
          "[coverage]")
{
    const std::vector<oracle::row> matrix = coverage::load_coverage("surface_matrix.tsv");
    const std::vector<oracle::row> axes = coverage::load_coverage("limit_axes.tsv");
    const std::uint64_t every_seed = seeds_within(std::numeric_limits<std::uintmax_t>::max());
    REQUIRE(every_seed > 0);
    CHECK(quotes_held(matrix, "evaluator corpus of ", every_seed) > 0);
    CHECK(quotes_held(axes, "evaluator corpus of ", every_seed) > 0);
    CHECK(quotes_held(matrix, "mutates from the ", seeds_within(campaign_seed_bound)) > 0);
}
