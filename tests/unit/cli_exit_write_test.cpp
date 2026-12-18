#include "verbs/verb_frontend.h"

#include <meios/diagnostic/level.h>
#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/source_location.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <fstream>
#include <ostream>
#include <sstream>
#include <utility>
#include <streambuf>
#include <filesystem>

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

class refusing_buf final : public std::streambuf
{
protected:
    int_type overflow(int_type) override
    {
        return traits_type::eof();
    }

    std::streamsize xsputn(const char_type *, std::streamsize) override
    {
        return 0;
    }
};

bool names_standard_output(const std::vector<record> &records)
{
    return records.size() == 1 && records.front().lvl == level::error
        && records.front().message.find("standard output") != std::string::npos;
}

int finish_into(std::ostream &result, recording_sink &console, int code)
{
    cli::verb_frontend front(console, result);
    front.io().out << "x";
    return front.finish(code);
}

}

TEST_CASE("cli_exit_write: a result stream already failed raises 0 to 1 and names standard output")
{
    recording_sink console;
    std::ostringstream result;
    result.setstate(std::ios::badbit);
    REQUIRE(finish_into(result, console, 0) == 1);
    REQUIRE(names_standard_output(console.records));
}

TEST_CASE("cli_exit_write: a stream refusing the write raises 0 to 1 and keeps a nonzero code the verb chose")
{
    for(const auto &[chosen, expected] : {std::pair{0, 1}, std::pair{3, 3}})
    {
        INFO("chosen " << chosen);
        recording_sink console;
        refusing_buf refusing;
        std::ostream result(&refusing);
        REQUIRE(finish_into(result, console, chosen) == expected);
        REQUIRE(names_standard_output(console.records));
    }
}

TEST_CASE("cli_exit_write: a result written to a full device raises 0 to 1")
{
    if(!std::filesystem::exists("/dev/full"))
        SKIP("no /dev/full on this platform");
    recording_sink console;
    std::ofstream result("/dev/full");
    REQUIRE(finish_into(result, console, 0) == 1);
    REQUIRE(names_standard_output(console.records));
}

TEST_CASE("cli_exit_write: a result written in full keeps 0 and logs nothing")
{
    recording_sink console;
    std::ostringstream result;
    REQUIRE(finish_into(result, console, 0) == 0);
    REQUIRE(result.str() == "x");
    REQUIRE(console.records.empty());
}

TEST_CASE("cli_exit_write: a verb that logged an error adds no record about a failed stream")
{
    recording_sink console;
    std::ostringstream result;
    result.setstate(std::ios::badbit);
    cli::verb_frontend front(console, result);
    front.io().out << "x";
    front.io().log.log(level::error, "verb failed");
    REQUIRE(front.finish(0) == 1);
    REQUIRE(console.records.size() == 1);
    REQUIRE(console.records.front().message == "verb failed");
}
