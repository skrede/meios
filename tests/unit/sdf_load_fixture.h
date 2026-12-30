#ifndef HPP_GUARD_MEIOS_UNIT_SDF_LOAD_FIXTURE_H
#define HPP_GUARD_MEIOS_UNIT_SDF_LOAD_FIXTURE_H

#include "sdf_fixture.h"
#include "xacro_include_tree.h"

#include <meios/sdf.h>
#include <meios/model.h>

#include <string>
#include <vector>
#include <filesystem>
#include <string_view>

namespace
{

using load_outcome = meios::expected<meios::load_result, meios::load_error>;

struct refused_text
{
    std::string text;
    meios::diagnostic_code code;
};

inline std::vector<refused_text> texts_without_a_robot()
{
    return {
            {"", meios::diagnostic_code::xml_parse_error},
            {" \n\t\n", meios::diagnostic_code::xml_parse_error},
            {in_sdf(""), meios::diagnostic_code::missing_required_field},
            {in_model(""), meios::diagnostic_code::no_links},
    };
}

inline std::filesystem::path written(const include_tree::tree &held, std::string_view text)
{
    return held.write("doc/arm.sdf", text);
}

inline bool whole(const load_outcome &loaded)
{
    return loaded.has_value() && loaded->diagnostics.empty() && loaded->claims == meios::all_claims;
}

// Neither of these can be read as a file.
inline std::vector<std::filesystem::path> unreadable_paths(const include_tree::tree &held)
{
    std::filesystem::create_directories(held.root() / "folder.sdf");
    return {held.root() / "absent.sdf", held.root() / "folder.sdf"};
}

// Notes every call, those of the frames and of the floating roots among them.
struct noting_sink
{
    std::vector<std::string> calls;

    void on_robot(const meios::robot_info &robot)
    {
        calls.push_back("robot " + robot.name);
    }

    void on_material(const meios::material<double> &mat)
    {
        calls.push_back("material " + mat.name);
    }

    void on_link(const meios::link<double> &node)
    {
        calls.push_back("link " + node.name);
    }

    void on_joint(const meios::joint<double> &edge)
    {
        calls.push_back("joint " + edge.name);
    }

    void on_frame(const meios::frame<double> &item)
    {
        calls.push_back("frame " + item.name);
    }

    void on_extension(const meios::extension &item)
    {
        calls.push_back("extension " + item.local);
    }

    void on_floating_root(const meios::floating_root<double> &item)
    {
        calls.push_back("floating root " + item.link);
    }

    void finish()
    {
        calls.push_back("finish");
    }
};

}

#endif
