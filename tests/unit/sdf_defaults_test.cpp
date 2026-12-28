#include "sdf_fixture.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

using meios::diagnostic_code;

namespace
{

std::string in_visual(const std::string &body)
{
    return "<visual name=\"shell\">" + whole_geometry + body + "</visual>";
}

std::string in_surface(const std::string &body)
{
    return "<collision name=\"hull\">" + whole_geometry + "<surface>" + body + "</surface></collision>";
}

void check_silent(const std::string &text)
{
    CAPTURE(text);
    const sdf_reading out = read_sdf(text);
    CHECK(out.records.empty());
    CHECK(out.claims == meios::all_claims);
    CHECK(out.sink.links.size() == 1);
}

void check_named_once(const std::string &text)
{
    CAPTURE(text);
    const sdf_reading out = read_sdf(text);
    CHECK(out.records.size() == 1);
    CHECK(coded(out, diagnostic_code::unsupported_element) == 1);
    CHECK_FALSE(parsed_whole(out));
    CHECK(out.sink.links.size() == 1);
}

}

TEST_CASE("a default written out in any spelling of its kind is silent", "[sdf][defaults]")
{
    for(const char *body : {"<static>false</static>", "<static>0</static>", "<static> FALSE </static>", "<allow_auto_disable>1</allow_auto_disable>"})
        check_silent(in_model(std::string(body) + "<link name=\"base\"/>"));
    for(const char *body : {"<gravity>1</gravity>", "<gravity>True</gravity>", "<gravity><![CDATA[true]]></gravity>", "<gravity/>", "<gravity> </gravity>"})
        check_silent(in_link(body));
    for(const char *body :
        {"<laser_retro>0.0</laser_retro>", "<laser_retro>+0</laser_retro>", "<laser_retro>-0e3</laser_retro>", "<material><specular>0 0.0 0e0 1.</specular></material>"})
        check_silent(in_link(in_visual(body)));
}

TEST_CASE("an unmodeled element that holds only defaults is silent as a whole", "[sdf][defaults]")
{
    for(const char *body : {"<velocity_decay><linear>0</linear></velocity_decay>", "<velocity_decay><!-- none --></velocity_decay>", "<velocity_decay xmlns:own=\"urn:own\"/>"})
        check_silent(in_link(body));
    check_silent(in_link(in_surface("<contact/>")));
    check_silent(in_link(in_surface("<contact>\n<ode><kp>1e12</kp></ode>\n<poissons_ratio>.3</poissons_ratio>\n</contact>")));
    check_silent(in_sdf("<light name=\"__default__\" type=\"point\"><specular>0.1 0.1 0.1 1</specular></light><model name=\"arm\"><link name=\"base\"/></model>"));
}

TEST_CASE("one value that is no default is named", "[sdf][defaults]")
{
    for(const char *body :
        {"<gravity>false</gravity>", "<gravity>yes</gravity>", "<velocity_decay>x</velocity_decay>", "<velocity_decay><linear>0</linear><angular>0.1</angular></velocity_decay>"})
        check_named_once(in_link(body));
    for(const char *body : {"<laser_retro>abc</laser_retro>", "<laser_retro>0 0</laser_retro>", "<laser_retro>++0</laser_retro>", "<laser_retro>nan</laser_retro>",
                            "<material><specular>0 0 0</specular></material>"})
        check_named_once(in_link(in_visual(body)));
    check_named_once(in_sdf("<light name=\"lamp\" type=\"point\"/><model name=\"arm\"><link name=\"base\"/></model>"));
}

TEST_CASE("an element that may stand any number of times says something by standing there", "[sdf][defaults]")
{
    check_named_once(in_link("<audio_sink/>"));
    check_named_once(in_link("<light name=\"__default__\" type=\"point\"/>"));
}

TEST_CASE("what a link writes to override its model is named and delivered, a default too", "[sdf][defaults]")
{
    for(const std::string name : {"self_collide", "enable_wind"})
        for(const char *value : {"false", "0", "true", ""})
        {
            const std::string written = '<' + name + '>' + value + "</" + name + '>';
            check_named_once(in_link(written));
            const sdf_reading alone = read_sdf(in_link(written));
            CHECK(coded(alone, diagnostic_code::unsupported_element, '<' + name + "> in <link name='base'>") == 1);
            CHECK(placed(alone) == std::vector<std::string>{name + " @ link:base:0:"});

            const sdf_reading both = read_sdf(in_model('<' + name + ">true</" + name + "><link name=\"base\">" + written + "</link><link name=\"tip\"/>"));
            CHECK(both.records.size() == 2);
            CHECK(placed(both) == std::vector<std::string>{name + " @ robot::0:", name + " @ link:base:0:"});
            CHECK(both.sink.extensions.back().text == value);
        }
}

TEST_CASE("the same default on a model overrides nothing and is silent", "[sdf][defaults]")
{
    for(const char *body : {"<self_collide>false</self_collide>", "<enable_wind>0</enable_wind>", "<self_collide/>"})
        check_silent(in_model(std::string(body) + "<link name=\"base\"/>"));
}

TEST_CASE("content of another namespace keeps an unmodeled element from being silent", "[sdf][defaults]")
{
    for(const char *body : {"<velocity_decay sim:by=\"me\"/>", "<velocity_decay><sim:note/></velocity_decay>", "<velocity_decay><linear sim:by=\"me\">0</linear></velocity_decay>"})
        check_named_once(in_link(body));
}
