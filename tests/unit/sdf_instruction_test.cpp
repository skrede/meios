#include "sdf_rendered.h"
#include "profile_table.h"
#include "sdf_instruction_documents.h"

#include "meios/sdf/sdf_table.h"

#include <catch2/catch_test_macros.hpp>

#include <set>
#include <string>
#include <vector>
#include <cstddef>
#include <fstream>
#include <iterator>
#include <algorithm>
#include <filesystem>
#include <string_view>

using meios::diagnostic_code;

namespace
{

std::set<std::string> element_names()
{
    std::set<std::string> names{"sdf"};
    for(const meios::detail::sdf_child &one : meios::detail::sdf_children())
        names.emplace(one.name);
    return names;
}

std::size_t end_of_markup(const std::string &text, std::size_t start)
{
    const std::string_view closing = text.compare(start, 4, "<!--") == 0 ? "-->" : text.compare(start, 9, "<![CDATA[") == 0 ? "]]>" : text.compare(start, 2, "<?") == 0 ? "?>" : ">";
    const std::size_t end          = text.find(closing, start);
    return end == std::string::npos ? text.size() : end + closing.size();
}

// The piece before the root and after every tag but the last: between any two elements and at the front of each value.
std::string planted(const std::string &text, const std::string &piece)
{
    std::string out = piece;
    std::size_t at  = 0;
    while(at < text.size())
    {
        const std::size_t open = std::min(text.find('<', at), text.size());
        const std::size_t end  = open == text.size() ? open : end_of_markup(text, open);
        out += text.substr(at, end - at);
        const bool tag = open < text.size() && text[open + 1] != '!' && text[open + 1] != '?';
        if(tag && text.find('<', end) != std::string::npos)
            out += piece;
        at = end;
    }
    return out;
}

// Blanks of the same length say nothing either, and leave every location where the instructions leave it.
void check_unseen(const std::string &text, const std::string &piece, const sdf_setup &setup)
{
    CHECK(rendered(read_sdf(planted(text, piece), setup)) == rendered(read_sdf(planted(text, std::string(piece.size(), ' ')), setup)));
}

std::vector<sdf_setup> setups()
{
    sdf_setup lowered;
    lowered.strict  = meios::strictness::skip;
    lowered.plugins = meios::plugin_policy::drop;
    return {sdf_setup{}, lowered};
}

std::string text_of(const std::filesystem::path &file)
{
    std::ifstream in(file, std::ios::binary);
    REQUIRE(in);
    return {std::istreambuf_iterator<char>(in), {}};
}

}

TEST_CASE("the documents of the comparisons that hold every element, a chain, a frame and joints are delivered", "[sdf][instruction]")
{
    const sdf_reading out = read_sdf(everything, setups().back());
    REQUIRE(out.sink.links.size() == 1);
    CHECK(out.sink.links.front().visuals.size() == 2);
    CHECK(out.sink.links.front().collisions.size() == 2);
    CHECK(out.sink.extensions.size() == 6);
    CHECK(coded(out, diagnostic_code::unknown_element, "<gravty>") == 1);
    CHECK(read_sdf(chained).sink.links.size() == 2);
    CHECK(read_sdf(framed).sink.frames.size() == 4);
    CHECK(read_sdf(jointed).sink.joints.size() == 1);
    CHECK(read_sdf(jointed).sink.extensions.size() == 2);
    REQUIRE(read_sdf(moving).sink.joints.size() == 1);
    CHECK(read_sdf(moving).sink.joints.front().dyn.has_value());
    REQUIRE(read_sdf(coupled).sink.joints.size() == 2);
    CHECK(read_sdf(coupled).sink.joints.front().couple.value().offset == -5.0);
}

TEST_CASE("a processing instruction named like an element is not taken for it", "[sdf][instruction]")
{
    const std::set<std::string> names = element_names();
    REQUIRE(names.size() > 200);
    for(const std::string &text : documents())
        for(const std::string &name : names)
            for(const std::string &piece : {"<?" + name + "?>", "<?" + name + " 1 2 3?>"})
            {
                CAPTURE(text, piece);
                check_unseen(text, piece, setups().back());
            }
}

TEST_CASE("instructions of every element name change nothing in any document of the rules", "[sdf][instruction]")
{
    std::string piece;
    for(const std::string &name : element_names())
        piece += "<?" + name + "?>";
    for(const profile::row &rule : profile::load_rows())
        for(sdf_setup &setup : setups())
        {
            CAPTURE(rule.fixture);
            setup.document = std::filesystem::path(MEIOS_SDF_FIXTURE_DIR) / "profile" / rule.fixture;
            check_unseen(text_of(setup.document), piece, setup);
        }
}

TEST_CASE("an instruction alone does not stand for the element it is named like", "[sdf][instruction]")
{
    CHECK(coded(read_sdf("<?sdf version=\"1.12\"?><robot name=\"arm\"/>"), diagnostic_code::unexpected_root, "<robot>") == 1);
    CHECK(read_sdf("<?sdf version=\"1.12\"?>").errors > 0);
    CHECK(coded(read_sdf(in_sdf("<?model name=\"arm\"?>")), diagnostic_code::missing_required_field) == 1);
    CHECK(coded(read_sdf(in_model("<?link name=\"base\"?>")), diagnostic_code::no_links) == 1);
    CHECK(read_sdf(in_model("<?frame name=\"tool\"?><link name=\"base\"/>")).sink.frames.size() == 2);
    CHECK(read_sdf(in_model("<?joint name=\"elbow\"?><link name=\"base\"/>")).sink.joints.empty());
    const std::string childless = "<joint name=\"elbow\" type=\"fixed\"><parent>base</parent><?child tip?></joint>";
    CHECK(coded(read_sdf(in_model("<link name=\"base\"/><link name=\"tip\"/>" + childless)), diagnostic_code::missing_required_field, "<child>") == 1);
    CHECK(read_sdf(in_joint("<?axis xyz=\"1 0 0\"?><?sensor name=\"s\"?><?physics?>")).records.empty());
    CHECK(read_sdf(in_joint("<?axis?><?sensor?>", "ball")).sink.extensions.empty());
    const sdf_reading open = read_sdf(in_joint("<axis><xyz>0 0 1</xyz><?limit?><limit><?lower 1?></limit><?dynamics?><?mimic joint=\"wrist\"?></axis><?axis2?>", "revolute"));
    CHECK(open.records.empty());
    CHECK(open.sink.joints.at(0).limits.value().lower_defaulted);
    CHECK_FALSE((open.sink.joints.at(0).dyn || open.sink.joints.at(0).couple));
    CHECK(coded(read_sdf(in_joint("<axis><xyz>0 0 1</xyz><mimic joint=\"elbow\"><?offset 1?></mimic></axis>", "revolute")), diagnostic_code::dangling_mimic) == 1);
    CHECK(coded(read_sdf(in_joint("<?axis?>", "revolute")), diagnostic_code::missing_axis) == 1);
    CHECK(coded(read_sdf(in_joint("<axis><?xyz 0 0 1?></axis>", "revolute")), diagnostic_code::missing_axis) == 1);
    CHECK(coded(read_sdf(in_link("<visual name=\"v\"><?geometry?></visual>")), diagnostic_code::missing_geometry) == 1);
    for(const char *body : {"<?plugin name=\"p\"?>", "<?sensor name=\"s\"?>", "<?include?>", "<?joint?>", "<?inertial?>"})
        CHECK(read_sdf(in_link(body)).records.empty());
}

TEST_CASE("an instruction named like an element still splits a value", "[sdf][instruction]")
{
    for(const std::string name : {"mass", "pose", "plugin", "note"})
    {
        const sdf_reading out = read_sdf(in_link("<inertial><mass>1<?" + name + "?>2</mass>" + inertia + "</inertial>"));
        CHECK(coded(out, diagnostic_code::invalid_number, "<mass>") == 1);
        CHECK(out.sink.calls.empty());
    }
}
