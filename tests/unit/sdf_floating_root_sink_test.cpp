#include "sdf_fixture.h"

#include <meios/diagnostic/level.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

using meios::level;
using meios::diagnostic_code;

namespace
{

std::string link_text(const std::string &name, const std::string &body = {})
{
    return "<link name=\"" + name + "\">" + body + "</link>";
}

std::string joint(const std::string &name, const std::string &parent, const std::string &child)
{
    return "<joint name=\"" + name + "\" type=\"fixed\"><parent>" + parent + "</parent><child>" + child + "</child></joint>";
}

struct noting_recorder : sdf_recorder
{
    void on_floating_root(const meios::floating_root<double> &item)
    {
        calls.push_back("floating root " + item.link);
    }
};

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

// What a sink without the callback is told about the floating roots alone.
std::vector<entry> told(const std::string &body)
{
    entry_log log;
    sdf_setup setup;
    setup.log = log;
    tree_sink sink;
    sdf_session(setup).parse(in_model(body), sink);
    CHECK_FALSE(sink.links.empty());
    std::erase_if(log.entries, [](const entry &one) { return one.message.find("on_floating_root") == std::string::npos; });
    return log.entries;
}

}

TEST_CASE("the floating roots come after the extensions and before the end", "[sdf][floating_root]")
{
    noting_recorder sink;
    sdf_session(sdf_setup()).parse(in_model(link_text("a", "<sim:mark/>") + link_text("b") + "<sim:mark/>"), sink);
    CHECK(sink.calls == std::vector<std::string>{"robot arm", "link a", "link b", "extension mark", "extension mark", "floating root a", "floating root b", "finish"});
}

TEST_CASE("a sink that takes no floating roots is warned once where a place is lost", "[sdf][floating_root]")
{
    for(const std::string &text : {link_text("zeta") + link_text("alpha"), link_text("base", "<pose>1 0 0 0 0 0</pose>")})
    {
        const std::vector<entry> warned = told(text);
        REQUIRE(warned.size() == 1);
        CHECK(warned.front().grade == level::warn);
        CHECK(warned.front().code == diagnostic_code::undelivered_data);
        CHECK(warned.front().loc.line == 0);
    }
    const std::vector<entry> informed = told(link_text("base"));
    REQUIRE(informed.size() == 1);
    CHECK(informed.front().grade == level::info);
    CHECK(told(link_text("base") + joint("anchor", "world", "base")).empty());
}
