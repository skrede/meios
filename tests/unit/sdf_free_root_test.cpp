#include "sdf_fixture.h"

#include <meios/diagnostic/level.h>
#include <meios/diagnostic/claims.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <algorithm>

using meios::level;
using meios::diagnostic_code;

namespace
{

constexpr meios::strictness settings[] = {meios::strictness::fail, meios::strictness::warn, meios::strictness::skip};

const std::string two_links = in_model("\n<link name=\"zeta\"/>\n<link name=\"alpha\"><pose>1 0 0 0 0 0</pose></link>");

struct entry
{
    level grade;
    diagnostic_code code;
    meios::source_location loc;
    std::string message;
};

class entry_log final : public meios::log_sink
{
public:
    using meios::log_sink::log;

    void log(level lvl, diagnostic_code code, const meios::source_location &loc, const std::string &message) override
    {
        entries.push_back({lvl, code, loc, message});
    }

    std::vector<entry> entries;
};

struct tree_sink
{
    std::vector<std::string> links;

    void on_robot(const meios::robot_info &)
    {
    }

    void on_material(const meios::material<double> &)
    {
    }

    void on_link(const meios::link<double> &node)
    {
        links.push_back(node.name);
    }

    void on_joint(const meios::joint<double> &)
    {
    }

    void finish()
    {
    }
};

}

TEST_CASE("each link that nothing holds is warned about at its line, in document order", "[sdf][free_root]")
{
    for(const meios::strictness strict : settings)
    {
        entry_log log;
        sdf_setup setup;
        setup.strict          = strict;
        setup.log             = log;
        const sdf_reading out = read_sdf(two_links, setup);
        CHECK(out.sink.links.size() == 2);
        CHECK(out.records.empty());
        REQUIRE(log.entries.size() == 2);
        for(const entry &one : log.entries)
        {
            CHECK(one.grade == level::warn);
            CHECK(one.code == diagnostic_code::undelivered_data);
        }
        CHECK(log.entries[0].loc.line == 2);
        CHECK(log.entries[0].message.find("<link name='zeta'>") != std::string::npos);
        CHECK(log.entries[1].loc.line == 3);
        CHECK(log.entries[1].message.find("<link name='alpha'>") != std::string::npos);
    }
}

TEST_CASE("a tree that the world holds is not free, and one beside it is", "[sdf][free_root]")
{
    const std::string held = "<link name=\"base\"/><link name=\"tip\"/><joint name=\"anchor\" type=\"fixed\"><parent>world</parent><child>base</child></joint>"
                             "<joint name=\"elbow\" type=\"fixed\"><parent>base</parent><child>tip</child></joint>";
    CHECK(read_sdf(in_model(held)).free_roots.empty());
    const sdf_reading out = read_sdf(in_model(held + "\n<link name=\"cart\"/>"));
    CHECK(out.records.empty());
    REQUIRE(out.free_roots.size() == 1);
    CHECK(out.free_roots.front().loc.line == 2);
    CHECK(out.free_roots.front().message.find("<link name='cart'>") != std::string::npos);
}

TEST_CASE("the warning says that the link is free and what does not arrive", "[sdf][free_root]")
{
    const sdf_reading out = read_sdf(in_link(""));
    REQUIRE(out.free_roots.size() == 1);
    for(const char *said : {"moves freely", "not marked yet", "arrives only as written"})
        CHECK(out.free_roots.front().message.find(said) != std::string::npos);
}

TEST_CASE("the warning for a free link costs no claim", "[sdf][free_root]")
{
    const sdf_reading out = read_sdf(two_links);
    REQUIRE(out.free_roots.size() == 2);
    CHECK(meios::claims_from(out.free_roots) == meios::all_claims);
    CHECK(out.claims == meios::all_claims);
    CHECK(out.errors == 0);
}

TEST_CASE("a refused document says nothing about free links", "[sdf][free_root]")
{
    for(const std::string &text :
        {in_model("<link name=\"a\"/><link name=\"b\"><kinematic>true</kinematic></link>"), in_link("<pose>x</pose>"),
         in_model("<link name=\"a\"/><link name=\"b\"/><joint name=\"j\" type=\"fixed\"><parent>a</parent><child>a</child></joint>"),
         in_model("<frame name=\"f\" attached_to=\"none\"/><link name=\"a\"/>"), in_sdf("<model name=\"arm\" canonical_link=\"none\"><link name=\"a\"/></model>")})
    {
        CAPTURE(text);
        const sdf_reading out = read_sdf(text);
        CHECK(out.records.size() == 1);
        CHECK(out.errors == 1);
        CHECK(out.free_roots.empty());
        CHECK(out.sink.calls.empty());
    }
}

TEST_CASE("a sink that takes no frames gets the links, the warnings and a word on the frames", "[sdf][free_root]")
{
    entry_log log;
    sdf_setup setup;
    setup.log = log;
    tree_sink sink;
    sdf_session(setup).parse(two_links, sink);
    CHECK(sink.links == std::vector<std::string>{"zeta", "alpha"});
    REQUIRE(log.entries.size() == 3);
    CHECK(std::ranges::count(log.entries, level::warn, &entry::grade) == 2);
    CHECK(log.entries.back().grade == level::info);
    CHECK(log.entries.back().code == diagnostic_code::undelivered_data);
    CHECK(log.entries.back().loc.line == 0);
}
