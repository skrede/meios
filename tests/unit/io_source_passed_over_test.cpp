#include "source_lookup_fixture.h"

#include <meios/io/source_stack.h>
#include <meios/io/source_lookup.h>
#include <meios/io/package_source.h>

#include <meios/diagnostic/level.h>
#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/diagnostic_code.h>
#include <meios/diagnostic/source_location.h>
#include <meios/diagnostic/operation_failure.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstdint>
#include <optional>
#include <algorithm>
#include <functional>
#include <string_view>
#include <system_error>

using acquisition_test::answer;
using acquisition_test::typed_source;

namespace
{

struct heard
{
    meios::level lvl;
    meios::diagnostic_code code;
    meios::source_location where;
    std::optional<meios::operation_failure> cause;
    std::string message;
};

struct listener
{
    std::reference_wrapper<std::vector<heard>> records;

    void operator()(meios::level lvl, const std::string &message) const
    {
        records.get().push_back({lvl, meios::diagnostic_code::unspecified, {}, std::nullopt, message});
    }

    void operator()(meios::level lvl, const meios::source_location &where, const std::string &message) const
    {
        records.get().push_back({lvl, meios::diagnostic_code::unspecified, where, std::nullopt, message});
    }

    void operator()(meios::level lvl, meios::diagnostic_code code, const meios::source_location &where, const std::string &message) const
    {
        records.get().push_back({lvl, code, where, std::nullopt, message});
    }

    void operator()(meios::level lvl, meios::diagnostic_code code, const meios::source_location &where, const meios::operation_failure &cause, const std::string &message) const
    {
        records.get().push_back({lvl, code, where, cause, message});
    }
};

struct containing_source
{
    meios::capability_descriptor capabilities() const
    {
        return {meios::source_kind::memory, false};
    }

    std::optional<meios::resolved_asset> locate(std::string_view, std::string_view) const
    {
        return std::nullopt;
    }

    meios::source_lookup_result try_locate(std::string_view, std::string_view) const
    {
        return meios::unexpected<meios::operation_failure>({meios::operation_kind::contain, std::make_error_code(std::errc::permission_denied)});
    }
};

// The shadow note asks every lower layer whether it would answer, so only the lookups that could serve a file count.
struct counting_source
{
    std::reference_wrapper<std::int32_t> lookups;

    meios::capability_descriptor capabilities() const
    {
        return {meios::source_kind::memory, false};
    }

    std::optional<meios::resolved_asset> locate(std::string_view, std::string_view) const
    {
        ++lookups.get();
        return meios::resolved_asset{"lower"};
    }

    bool answers(std::string_view, std::string_view) const
    {
        return true;
    }
};

const meios::source_location written_at{"robot.urdf", 7, 3};

typed_source fails(int error)
{
    return typed_source{answer::failed, "", error};
}

typed_source holds(const std::string &path)
{
    return typed_source{answer::found, path, 0};
}

void passed_over(const heard &record, const std::string &rank, int native)
{
    INFO(record.message);
    CHECK(record.lvl == meios::level::warn);
    CHECK(record.code == meios::diagnostic_code::unresolved_asset);
    REQUIRE(record.cause.has_value());
    CHECK(record.cause->operation == meios::operation_kind::canonicalize);
    CHECK(record.cause->native.value() == native);
    CHECK(record.message.find("\"pkg/file\" passed over in layer " + rank) != std::string::npos);
    CHECK(record.message.find("canonicalize") != std::string::npos);
    CHECK(record.message.find(std::to_string(native)) != std::string::npos);
}

}

TEST_CASE("each layer that failed above the answer is warned about once, by rank and at the given location", "[io][lookup]")
{
    std::vector<heard> records;
    meios::log_sink_f log{listener{records}};
    meios::source_stack stack{fails(17), fails(19), holds("low")};

    REQUIRE(stack.try_locate("pkg", "file", written_at, log)->value().path() == "low");
    REQUIRE(records.size() == 2);
    passed_over(records[0], "0", 17);
    passed_over(records[1], "1", 19);
    for(const heard &record : records)
        CHECK(meios::to_string(record.where) == meios::to_string(written_at));
}

TEST_CASE("a passed-over failure is warned about before the lower layers the answer shadows", "[io][lookup]")
{
    std::vector<heard> records;
    meios::log_sink_f log{listener{records}};
    meios::source_stack stack{fails(17), holds("low"), holds("lowest")};

    REQUIRE(stack.try_locate("pkg", "file", written_at, log)->value().path() == "low");
    REQUIRE(records.size() == 2);
    passed_over(records[0], "0", 17);
    CHECK(records[1].lvl == meios::level::info);
    CHECK(records[1].message.find("lower-precedence layer 2") != std::string::npos);
}

TEST_CASE("a failure no layer answers below is returned and not warned about", "[io][lookup]")
{
    std::vector<heard> records;
    meios::log_sink_f log{listener{records}};
    meios::source_stack failed{fails(17), fails(19)};
    meios::source_stack refused{fails(17), containing_source{}};

    REQUIRE(failed.try_locate("pkg", "file", written_at, log).error().native.value() == 17);
    REQUIRE(refused.try_locate("pkg", "file", written_at, log).error().operation == meios::operation_kind::contain);
    REQUIRE(records.empty());
}

TEST_CASE("a containment refusal is returned without a warning and no lower layer is looked in", "[io][lookup][containment]")
{
    std::vector<heard> records;
    std::int32_t lookups = 0;
    meios::log_sink_f log{listener{records}};
    meios::source_stack stack{containing_source{}, counting_source{lookups}};

    const meios::source_lookup_result found = stack.try_locate("pkg", "file", written_at, log);
    REQUIRE_FALSE(found.has_value());
    CHECK(found.error().operation == meios::operation_kind::contain);
    CHECK(lookups == 0);
    CHECK(std::ranges::count(records, meios::level::warn, &heard::lvl) == 0);
}

TEST_CASE("a lookup without a location gives the same warning and names no file", "[io][lookup]")
{
    std::vector<heard> records;
    meios::log_sink_f log{listener{records}};
    meios::source_stack stack{fails(17), holds("low")};

    REQUIRE(stack.try_locate("pkg", "file", log)->value().path() == "low");
    REQUIRE(records.size() == 1);
    passed_over(records.front(), "0", 17);
    CHECK(records.front().where.file.empty());
}
