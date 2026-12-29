#include "sdf_fixture.h"
#include "profile_table.h"

#include <meios/diagnostic/level.h>
#include <meios/diagnostic/claims.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <utility>
#include <iterator>
#include <algorithm>
#include <filesystem>
#include <string_view>

using meios::level;
using meios::strictness;
using meios::diagnostic_code;

namespace
{

constexpr strictness settings[] = {strictness::fail, strictness::warn, strictness::skip};

// A lower setting reads past these four faults of the XML and past no other refusal.
constexpr std::string_view lowered_codes[] = {"duplicate_attribute", "additional_root_element", "trailing_content", "comment_interrupting"};

struct graded
{
    level grade;
    diagnostic_code code;
    std::int32_t line;
};

class grade_log final : public meios::log_sink
{
public:
    using meios::log_sink::log;

    void log(level lvl, diagnostic_code code, const meios::source_location &loc, const std::string &) override
    {
        records.push_back({lvl, code, loc.line});
    }

    std::vector<graded> records;
};

struct row_reading
{
    sdf_reading out;
    std::vector<graded> records;
};

std::vector<profile::row> rows_of(std::string_view verdict)
{
    std::vector<profile::row> rows = profile::load_rows();
    std::erase_if(rows, [&](const profile::row &one) { return one.verdict != verdict; });
    return rows;
}

row_reading read_row(const profile::row &rule, sdf_setup setup = {})
{
    setup.document = std::filesystem::path(MEIOS_SDF_FIXTURE_DIR) / "profile" / rule.fixture;
    std::ifstream in(setup.document, std::ios::binary);
    REQUIRE(in);
    grade_log log;
    setup.log       = log;
    sdf_reading out = read_sdf(std::string(std::istreambuf_iterator<char>(in), {}), setup);
    for(const meios::captured_diagnostic &one : out.records)
        UNSCOPED_INFO(one.loc.line << ": " << meios::to_string(one.code) << ": " << one.message);
    const auto free = std::ranges::stable_partition(log.records, [](const graded &one) { return one.code != diagnostic_code::undelivered_data || one.line == 0; });
    CHECK(free.size() == out.free_roots.size());
    CHECK(std::ranges::all_of(free, [](const graded &one) { return one.grade == level::warn; }));
    log.records.erase(free.begin(), free.end());
    CHECK(out.records.size() == log.records.size());
    return {std::move(out), std::move(log.records)};
}

row_reading read_row_at(const profile::row &rule, strictness strict)
{
    sdf_setup setup;
    setup.strict = strict;
    return read_row(rule, setup);
}

// Whether there is a record, and each has the level, the code and a line.
bool only(const row_reading &read, level grade, std::string_view code)
{
    return !read.records.empty() && std::ranges::all_of(read.records, [&](const graded &one) { return one.grade == grade && meios::to_string(one.code) == code && one.line > 0; });
}

// to_string answers "unknown" past the last code.
meios::completeness claims_after(std::string_view code)
{
    for(std::int32_t value = 0; meios::to_string(static_cast<diagnostic_code>(value)) != "unknown"; ++value)
        if(meios::to_string(static_cast<diagnostic_code>(value)) == code)
            return meios::all_claims & ~meios::cleared_by(static_cast<diagnostic_code>(value));
    return meios::completeness::none;
}

// A link that no joint has as its child is free, and is warned about, except the one that stands for the world.
bool delivered(const row_reading &read)
{
    const sdf_recorder &sink = read.out.sink;
    const auto links         = std::ranges::count_if(sink.links, [](const meios::link<double> &one) { return one.name != "world"; });
    return read.out.errors == 0 && std::ranges::count(sink.calls, "finish") == 1 && read.out.free_roots.size() == static_cast<std::size_t>(links) - sink.joints.size();
}

}

TEST_CASE("the table of rules reaches the runner whole", "[sdf][profile]")
{
    const std::vector<profile::row> rows = profile::load_rows();
    REQUIRE_FALSE(rows.empty());
    for(const profile::row &rule : rows)
    {
        INFO(rule.fixture);
        CHECK(profile::declared_verdict(rule.verdict));
        CHECK_FALSE(rule.rule.empty());
    }
}

TEST_CASE("a refusing row gives an error with its code at a line, and the sink no call", "[sdf][profile]")
{
    for(const profile::row &rule : rows_of("refuse"))
    {
        INFO(rule.fixture);
        const row_reading read = read_row_at(rule, strictness::fail);
        CHECK(only(read, level::error, rule.code));
        CHECK(read.out.sink.calls.empty());
        CHECK(read.out.free_roots.empty());
    }
}

TEST_CASE("a lower setting reads past four faults of the XML and past no other refusal", "[sdf][profile]")
{
    for(const profile::row &rule : rows_of("refuse"))
        for(const strictness strict : {strictness::warn, strictness::skip})
        {
            INFO(rule.fixture);
            const bool lowered     = std::ranges::find(lowered_codes, rule.code) != std::ranges::end(lowered_codes);
            const row_reading read = read_row_at(rule, strict);
            CHECK(delivered(read) == lowered);
            CHECK(read.out.sink.calls.empty() == !lowered);
            CHECK(read.out.claims == claims_after(rule.code));
            if(lowered && strict == strictness::skip)
                CHECK(read.records.empty());
            else
                CHECK(only(read, lowered ? level::warn : level::error, rule.code));
        }
}

TEST_CASE("a dropping row gives one warning with its code, and the model, at every setting", "[sdf][profile]")
{
    for(const profile::row &rule : rows_of("drop"))
        for(const strictness strict : settings)
        {
            INFO(rule.fixture);
            const row_reading read = read_row_at(rule, strict);
            CHECK(delivered(read));
            CHECK(read.records.size() == 1);
            CHECK(only(read, level::warn, rule.code));
            CHECK(read.out.claims == claims_after(rule.code));
        }
}

TEST_CASE("an accepting row gives the model with every claim, and no word but on its free links", "[sdf][profile]")
{
    for(const profile::row &rule : rows_of("accept"))
    {
        INFO(rule.fixture);
        const row_reading read = read_row(rule);
        CHECK(delivered(read));
        CHECK(read.records.empty());
        CHECK(read.out.claims == meios::all_claims);
    }
}

TEST_CASE("a document refused for a plugin is read without it when the caller drops plugins", "[sdf][profile]")
{
    std::vector<profile::row> rows = rows_of("refuse");
    std::erase_if(rows, [](const profile::row &one) { return one.code != "plugin_refused"; });
    REQUIRE_FALSE(rows.empty());
    for(const profile::row &rule : rows)
    {
        INFO(rule.fixture);
        sdf_setup setup;
        setup.plugins          = meios::plugin_policy::drop;
        const row_reading read = read_row(rule, setup);
        CHECK(delivered(read));
        CHECK(read.records.size() == 1);
        CHECK(only(read, level::warn, "plugin_dropped"));
        CHECK(read.out.claims == meios::all_claims);
    }
}
