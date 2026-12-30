#include "profile_table.h"
#include "record_leaves.h"
#include "sdf_load_fixture.h"

#include <meios/urdf.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <algorithm>
#include <filesystem>
#include <string_view>

namespace
{

constexpr std::size_t chain_length = 100000;

std::filesystem::path profile_directory()
{
    return std::filesystem::path(MEIOS_SDF_FIXTURE_DIR) / "profile";
}

std::vector<std::string> accepted_fixtures()
{
    std::vector<std::string> out;
    for(const profile::row &one : profile::load_rows())
        if(one.verdict == "accept")
            out.push_back(one.fixture);
    REQUIRE_FALSE(out.empty());
    return out;
}

std::string with_line_ends(std::string_view text, std::string_view line_end)
{
    std::string out;
    for(const char one : text)
        if(one == '\n')
            out += line_end;
        else if(one != '\r')
            out += one;
    return out;
}

meios::model<double> parsed(const std::filesystem::path &file)
{
    sdf_setup setup;
    setup.document = file;
    meios::log_sink silent;
    meios::world_recorder recorder(silent, meios::topology_policy::skip);
    sdf_session(setup).parse(include_tree::read_file(file), recorder);
    return recorder.take_model();
}

void check_same_records(const meios::model<double> &left, const meios::model<double> &right)
{
    const record_leaves::leaves one   = record_leaves::leaves_of(left);
    const record_leaves::leaves other = record_leaves::leaves_of(right);
    REQUIRE(one.size() == other.size());
    for(std::size_t at = 0; at < one.size(); ++at)
        if(one[at].at != other[at].at || one[at].text != other[at].text)
            FAIL_CHECK(one[at].at << " is '" << one[at].text << "' and " << other[at].at << " is '" << other[at].text << '\'');
}

std::string joined_chain()
{
    std::string links = "<link name=\"n0\"/>";
    std::string joints;
    for(std::size_t at = 1; at < chain_length; ++at)
    {
        const std::string child = std::to_string(at);
        links += "<link name=\"n" + child + "\"/>";
        joints += "<joint name=\"j" + child + "\" type=\"fixed\"><parent>n" + std::to_string(at - 1) + "</parent><child>n" + child + "</child></joint>";
    }
    return in_model(links + joints);
}

}

TEST_CASE("two links that nothing holds load as two floating roots and two trees", "[sdf][load_sdf]")
{
    const load_outcome loaded = meios::load_sdf(profile_directory() / "two_free_links.sdf");
    REQUIRE(whole(loaded));
    CHECK(loaded->robot.name == "two_free_links");
    CHECK(loaded->robot.links.size() == 2);
    REQUIRE(loaded->robot.floating_roots.size() == 2);
    CHECK(loaded->robot.floating_roots.back().link == "target");
    CHECK(loaded->robot.floating_roots.back().initial.translation.x == 1.0);
    CHECK(loaded->robot.topo.roots == std::vector<int>{0, 1});
    CHECK(loaded->robot.topo.order.size() == 2);
}

TEST_CASE("the topology has a root for the world and one for each tree beside it", "[sdf][load_sdf]")
{
    const include_tree::tree held;
    const std::string joints  = "<joint name=\"mount\" type=\"fixed\"><parent>world</parent><child>base</child></joint>"
                                "<joint name=\"grip\" type=\"ball\"><parent>cup</parent><child>lid</child></joint>";
    const load_outcome loaded = meios::load_sdf(written(held, in_model("<link name=\"base\"/><link name=\"cup\"/><link name=\"lid\"/>" + joints)));
    REQUIRE(whole(loaded));
    std::vector<std::string> roots;
    for(const int root : loaded->robot.topo.roots)
        roots.push_back(loaded->robot.links.at(static_cast<std::size_t>(root)).name);
    std::ranges::sort(roots);
    CHECK(roots == std::vector<std::string>{"cup", "world"});
    CHECK(loaded->robot.topo.order.size() == 4);
    REQUIRE(loaded->robot.floating_roots.size() == 1);
    CHECK(loaded->robot.floating_roots.front().link == "cup");
}

TEST_CASE("each accepted document gives by path the records its text gives through the parser", "[sdf][load_sdf]")
{
    for(const std::string &fixture : accepted_fixtures())
    {
        INFO(fixture);
        const load_outcome loaded = meios::load_sdf(profile_directory() / fixture);
        REQUIRE(whole(loaded));
        check_same_records(loaded->robot, parsed(profile_directory() / fixture));
    }
}

TEST_CASE("the line ends of a file change no record", "[sdf][load_sdf]")
{
    const include_tree::tree held;
    std::filesystem::copy(profile_directory(), held.root() / "profile", std::filesystem::copy_options::recursive);
    for(const std::string &fixture : accepted_fixtures())
    {
        INFO(fixture);
        const std::string text      = include_tree::read_file(profile_directory() / fixture);
        const load_outcome unix_end = meios::load_sdf(held.write("profile/" + fixture, with_line_ends(text, "\n")));
        const load_outcome dos_end  = meios::load_sdf(held.write("profile/" + fixture, with_line_ends(text, "\r\n")));
        REQUIRE(whole(unix_end));
        REQUIRE(whole(dos_end));
        check_same_records(unix_end->robot, dos_end->robot);
    }
}

TEST_CASE("a chain of many links loads to its end", "[sdf][load_sdf]")
{
    const include_tree::tree held;
    const load_outcome loaded = meios::load_sdf(written(held, joined_chain()));
    REQUIRE(whole(loaded));
    CHECK(loaded->robot.links.size() == chain_length);
    CHECK(loaded->robot.topo.roots == std::vector<int>{0});
    CHECK(loaded->robot.topo.order.size() == chain_length);
}
