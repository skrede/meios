#include "cli_output_fixture.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <cstddef>
#include <algorithm>

namespace
{

std::string joined(std::size_t from, std::size_t to, bool sdf)
{
    const std::string parent = "l" + std::to_string(from);
    const std::string child  = "l" + std::to_string(to);
    const std::string open   = "<joint name=\"j" + std::to_string(from) + "\" type=\"fixed\">";
    if(sdf)
        return open + "<parent>" + parent + "</parent><child>" + child + "</child></joint>";
    return open + "<parent link=\"" + parent + "\"/><child link=\"" + child + "\"/></joint>";
}

std::string chain(std::size_t joints, bool sdf)
{
    std::string text = sdf ? "<sdf version=\"1.12\"><model name=\"m\">" : "<robot name=\"m\">";
    for(std::size_t i = 0; i <= joints; ++i)
        text += "<link name=\"l" + std::to_string(i) + "\"/>";
    for(std::size_t i = 0; i < joints; ++i)
        text += joined(i, i + 1, sdf);
    return text + (sdf ? "</model></sdf>" : "</robot>");
}

const std::string looped = "<robot name=\"m\"><link name=\"top\"/><link name=\"l0\"/><link name=\"l1\"/><link name=\"l2\"/>" + joined(0, 1, false) + joined(1, 0, false)
    + "<joint name=\"out\" type=\"fixed\"><parent link=\"l1\"/><child link=\"l2\"/></joint></robot>";

}

TEST_CASE("cli_tree: a chain is drawn down to 1000 levels and refused below, in either format")
{
    const scratch_tree tree("meios_cli_tree_depth");
    for(const bool sdf : {true, false})
    {
        CAPTURE(sdf);
        const verb_run drawn = ran_tree(tree.write("deep", chain(1000, sdf)));
        CHECK(drawn.code == 0);
        CHECK(std::count(drawn.out.begin(), drawn.out.end(), '\n') == 1001);
        const verb_run refused = ran_tree(tree.write("deeper", chain(1001, sdf)));
        CHECK(refused.code == 1);
        CHECK(refused.out.empty());
        CHECK(refused.err.find("cannot draw the tree below link 'l0': it is deeper than 1000 levels; --dot writes a robot of any depth") != std::string::npos);
    }
}

TEST_CASE("cli_tree: a chain of 40,000 links is refused in the drawing and written as DOT")
{
    const scratch_tree tree("meios_cli_tree_long");
    const std::string document = tree.write("long.sdf", chain(39999, true));
    CHECK(ran_tree(document).code == 1);
    const verb_run dot = ran_tree(document, true);
    CHECK(dot.code == 0);
    CHECK(dot.out.find("l39999") != std::string::npos);
}

TEST_CASE("cli_tree: --root on a cycle is an error, and below a cycle it draws")
{
    const scratch_tree tree("meios_cli_tree_cycle");
    const std::string document = tree.write("looped.urdf", looped);
    for(const std::string root : {"l0", "l1"})
    {
        const verb_run run = ran_tree(document, false, root);
        CHECK(run.code == 1);
        CHECK(run.out.empty());
        CHECK(run.err.find("(link_on_cycle) cannot draw the tree below link '" + root + "': it is on a cycle") != std::string::npos);
    }
    CHECK(ran_tree(document, false, "l2").out == "l2\n");
    CHECK(ran_tree(document).out == "top\n");
}
