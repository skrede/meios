#include "meios/detail/shortened.h"

#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/capturing_log_sink.h"

#include <catch2/catch_test_macros.hpp>

#include <tuple>
#include <string>
#include <vector>
#include <cstddef>

using meios::level;
using meios::detail::shortened;

namespace
{

std::string naming(const std::string &name)
{
    return "<link name='" + name + "'> is held by <joint name='elbow'>, and not by <joint name='" + name + "'>";
}

}

TEST_CASE("a message of up to 1000 bytes is kept as it is, whatever it quotes", "[model][diagnostic]")
{
    const std::string whole = "'" + std::string(998, 'a') + "'";
    CHECK(shortened(whole) == whole);
    CHECK(shortened({}).empty());
    const std::string unquoted(8000, 'a');
    CHECK(shortened(unquoted) == unquoted);
}

TEST_CASE("a long message keeps its words, and both ends of each long name", "[model][diagnostic]")
{
    const std::string name = "first" + std::string(100000, 'a') + "last";
    const std::string kept = "first" + std::string(115, 'a') + "[... 99829 bytes left out ...]" + std::string(56, 'a') + "last";
    CHECK(shortened(naming(name)) == naming(kept));
}

TEST_CASE("a shortened message is not shortened again, so that its counts stay true", "[model][diagnostic]")
{
    std::string many;
    for(std::size_t at = 0; at < 6; ++at)
        many += naming(std::string(5000, 'a')) + " and ";
    CHECK(many.size() > 60000);
    CHECK(shortened(many).size() > 1000);
    CHECK(shortened(shortened(many)) == shortened(many));
    CHECK(shortened("'" + std::string(228, 'a') + "'" + std::string(1000, 'b')) == "'" + std::string(228, 'a') + "'" + std::string(1000, 'b'));
}

TEST_CASE("no message is longer than its limit, however its quotation marks stand", "[model][diagnostic]")
{
    std::string marks;
    while(marks.size() < 100000)
        marks += "a'b";
    for(const std::string &text : {marks, "'" + marks, std::string(100000, '\''), std::string(100000, 'a'), "it's " + std::string(100000, 'a')})
    {
        const std::string found = shortened(text);
        CHECK(found.size() <= 8000);
        CHECK(shortened(found) == found);
        CHECK(found.find(" bytes left out ...]") != std::string::npos);
    }
}

TEST_CASE("no character is parted where a name is shortened", "[model][diagnostic]")
{
    for(const std::string character : {"\xC3\xA9", "\xE2\x82\xAC", "\xF0\x9F\xA4\x96"})
        for(std::size_t before = 0; before < 4; ++before)
        {
            std::string name(before, 'a');
            while(name.size() < 2000)
                name += character;
            const std::string found = shortened("'" + name + "'");
            const std::size_t open  = found.find("[... ");
            REQUIRE(open != std::string::npos);
            CHECK(found.substr(open - character.size(), character.size()) == character);
            CHECK(found.substr(found.find(" ...]") + 5, character.size()) == character);
        }
}

TEST_CASE("a capturing sink keeps and passes on the same shortened message", "[model][diagnostic]")
{
    std::vector<std::string> passed;
    const auto keep = [&passed](const auto &...parts) { passed.push_back(std::get<sizeof...(parts) - 1>(std::tie(parts...))); };
    meios::log_sink_f inner(keep);
    meios::capturing_log_sink capture(inner);
    const std::string message = naming(std::string(5000, 'a'));
    capture.log(level::warn, message);
    capture.log(level::warn, meios::source_location{}, message);
    capture.log(level::error, meios::diagnostic_code::unspecified, meios::source_location{}, message);
    capture.log(level::error, meios::diagnostic_code::unspecified, meios::source_location{}, meios::operation_failure{}, message);
    REQUIRE((capture.size() == 4 && passed.size() == 4));
    for(std::size_t at = 0; at < 4; ++at)
        CHECK((capture.records()[at].message == shortened(message) && passed[at] == shortened(message)));
}
