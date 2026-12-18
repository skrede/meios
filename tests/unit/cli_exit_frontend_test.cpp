#include "verbs/verb_frontend.h"

#include <meios/diagnostic/level.h>
#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/diagnostic_code.h>
#include <meios/diagnostic/source_location.h>
#include <meios/diagnostic/operation_failure.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <sstream>
#include <utility>
#include <system_error>

using namespace meios;

namespace
{

struct record
{
    level lvl;
    std::string message;
};

class recording_sink final : public log_sink
{
public:
    using log_sink::log;

    recording_sink()
            : records()
    {
    }

    void log(level lvl, const std::string &message) override
    {
        records.push_back({lvl, message});
    }

    void log(level lvl, const source_location &, const std::string &message) override
    {
        records.push_back({lvl, message});
    }

    std::vector<record> records;
};

struct outcome
{
    int code;
    std::string written;
    std::vector<record> records;
};

// Stands for a verb body: it writes "x" as its result, logs the given records, and returns the given code.
outcome run_stub(const std::vector<level> &levels, int code)
{
    recording_sink console;
    std::ostringstream result;
    cli::verb_frontend front(console, result);
    front.io().out << "x";
    for(level lvl : levels)
        front.io().log.log(lvl, std::string(to_string(lvl)));
    const int finished = front.finish(code);
    return {finished, result.str(), std::move(console.records)};
}

}

TEST_CASE("cli_exit_frontend: empty, a verb that logged nothing keeps 0 and its output")
{
    const outcome ran = run_stub({}, 0);
    REQUIRE(ran.code == 0);
    REQUIRE(ran.written == "x");
}

TEST_CASE("cli_exit_frontend: empty, a verb that logged nothing keeps a nonzero code it chose and its output")
{
    const outcome ran = run_stub({}, 3);
    REQUIRE(ran.code == 3);
    REQUIRE(ran.written == "x");
}

TEST_CASE("cli_exit_frontend: warning, info, trace and debug records never change the code or the output")
{
    for(level lvl : {level::warn, level::info, level::trace, level::debug})
    {
        INFO("level " << to_string(lvl));
        const outcome ran = run_stub({lvl}, 0);
        REQUIRE(ran.code == 0);
        REQUIRE(ran.written == "x");
    }
}

TEST_CASE("cli_exit_frontend: empty, a single error record raises 0 to 1 and withholds the output")
{
    const outcome ran = run_stub({level::error}, 0);
    REQUIRE(ran.code == 1);
    REQUIRE(ran.written.empty());
}

TEST_CASE("cli_exit_frontend: adjacency, a warning then an error fails the verb")
{
    const outcome ran = run_stub({level::warn, level::error}, 0);
    REQUIRE(ran.code == 1);
    REQUIRE(ran.written.empty());
}

TEST_CASE("cli_exit_frontend: adjacency, an error then a warning fails the verb")
{
    const outcome ran = run_stub({level::error, level::warn}, 0);
    REQUIRE(ran.code == 1);
    REQUIRE(ran.written.empty());
}

TEST_CASE("cli_exit_frontend: an error record never lowers a code the verb chose")
{
    const outcome ran = run_stub({level::error}, 2);
    REQUIRE(ran.code == 2);
    REQUIRE(ran.written.empty());
}

TEST_CASE("cli_exit_frontend: ordering, the console sees each record once and in arrival order")
{
    const outcome ran = run_stub({level::info, level::error, level::warn}, 0);
    REQUIRE(ran.records.size() == 3);
    REQUIRE(ran.records[0].lvl == level::info);
    REQUIRE(ran.records[1].lvl == level::error);
    REQUIRE(ran.records[2].lvl == level::warn);
}

TEST_CASE("cli_exit_frontend: ordering, the result reaches its stream only at finish, in the order it was written")
{
    recording_sink console;
    std::ostringstream result;
    cli::verb_frontend front(console, result);
    front.io().out << "a";
    front.io().log.log(level::warn, "between");
    front.io().out << "b";
    REQUIRE(result.str().empty());
    REQUIRE(console.records.size() == 1);
    REQUIRE(front.finish(0) == 0);
    REQUIRE(result.str() == "ab");
}

TEST_CASE("cli_exit_frontend: an error through the coded and the caused overloads is counted too")
{
    recording_sink console;
    std::ostringstream result;
    cli::verb_frontend front(console, result);
    front.io().log.log(level::error, diagnostic_code::unspecified, source_location{}, "coded");
    front.io().log.log(level::error, diagnostic_code::unspecified, source_location{}, operation_failure{operation_kind::open, std::error_code{}}, "caused");
    REQUIRE(front.io().errors == 2);
    REQUIRE(console.records.size() == 2);
    REQUIRE(front.finish(0) == 1);
    REQUIRE(result.str().empty());
}
