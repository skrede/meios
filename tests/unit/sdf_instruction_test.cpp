#include "sdf_rendered.h"
#include "profile_table.h"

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

const std::string inertia     = "<inertia><ixx>1</ixx><ixy>0.1</ixy><ixz>0.2</ixz><iyy>1.5</iyy><iyz>0.3</iyz><izz>2</izz></inertia>";
const std::string mesh_visual = "<visual name=\"shell\"><pose>0 0 0 0 0 0</pose><geometry><mesh><uri>a.stl</uri><scale>1 2 3</scale></mesh></geometry>"
                                "<material><ambient>1 0 0 1</ambient><diffuse>0.1 0.2 0.3 0.4</diffuse></material></visual>";
const std::string friction    = "<ode><mu>0.9</mu><mu2>0.8</mu2><fdir1>1 0 0</fdir1><slip1>0.1</slip1><slip2>0.2</slip2></ode>"
                                "<bullet><friction>0.4</friction><friction2>0.3</friction2><fdir1>0 1 0</fdir1><rolling_friction>0.05</rolling_friction></bullet>";

// Every element the reader looks up by its name, beside a shape without a record and trees that are delivered.
const std::string everything =
        in_sdf("<light name=\"lamp\" type=\"point\"/><model name=\"arm\"><static>false</static><self_collide>true</self_collide><pose/>\n<link name=\"base\"><kinematic>0</kinematic>"
               "<gravity>true</gravity><pose/><inertial><pose/><mass>2</mass>" +
               inertia + "</inertial>\n" + mesh_visual + "<visual name=\"lid\"><geometry><sphere><radius>3</radius></sphere></geometry></visual>" +
               "<visual name=\"cap\"><geometry><capsule><radius>1</radius></capsule></geometry></visual>\n<collision name=\"hull\"><pose/>" + whole_geometry + "<surface><friction>" +
               friction + "</friction></surface></collision><collision name=\"knob\"><geometry><cylinder><radius>1</radius><length>2</length></cylinder></geometry></collision>\n" +
               "<sensor name=\"eye\" type=\"multicamera\"><camera name=\"left\"><image><width>4</width></image></camera><camera name=\"right\"/></sensor><plugin name=\"p\"/>" +
               "<sim:tag a=\"1\"><mass>1</mass></sim:tag><gravty/></link></model>");

const std::string placed_off = "<pose>1 2 3 0 0 0</pose>";
const std::string frame_off  = "<pose relative_to=\"tip\">0 0 0 0 0 0</pose>";

// Measured in another link, a link and a visual.
const std::string chained = in_model("<link name=\"base\">" + frame_off + "<visual name=\"v\"><pose relative_to=\"tip\">1 2 3 0 0 0</pose>" + whole_geometry +
                                     "</visual></link><link name=\"tip\">" + placed_off + "</link>");

// A visual measured in a frame, which is attached to one link and measured in the other.
const std::string framed = in_model("<link name=\"base\"><visual name=\"v\"><pose relative_to=\"tool\"/>" + whole_geometry +
                                    "</visual></link><frame name=\"tool\" attached_to=\"tip\"><pose relative_to=\"base\">1 2 3 0 0 0</pose></frame><link name=\"tip\"/>");

// A joint whose child is a frame, measured in the other link, with a sensor and an axis it has no use for.
const std::string jointed = in_model("<link name=\"base\"/><link name=\"tip\">" + placed_off + "</link><frame name=\"tool\" attached_to=\"tip\"/><joint name=\"elbow\" type=\"ball\">" +
                                     "<pose relative_to=\"base\">1 0 0 0 0 0</pose><parent>base</parent><child>tool</child>" +
                                     "<sensor name=\"ft\" type=\"force_torque\"/><axis><xyz>1 0 0</xyz></axis></joint>");

std::vector<std::string> documents()
{
    std::vector<std::string> all = {everything,
                                    chained,
                                    framed,
                                    jointed,
                                    in_model("<link name=\"base\"/><joint name=\"elbow\" type=\"fixed\"/>"),
                                    in_model(""),
                                    in_link("<inertial>" + inertia + "</inertial>"),
                                    in_link("<visual name=\"v\"><geometry/></visual>"),
                                    in_link("<visual name=\"v\"/>")};
    for(const std::string &pose : {placed_off, frame_off})
        for(const std::string &text : {in_model(pose + "<link name=\"base\"/>"), in_link(pose), in_link("<inertial>" + pose + "<mass>2</mass>" + inertia + "</inertial>"),
                                       in_link("<visual name=\"v\">" + pose + whole_geometry + "</visual>"), in_link("<collision name=\"c\">" + pose + whole_geometry + "</collision>")})
            all.push_back(text);
    return all;
}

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

TEST_CASE("the documents of the comparisons that hold every element, a chain, a frame and a joint are delivered", "[sdf][instruction]")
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
