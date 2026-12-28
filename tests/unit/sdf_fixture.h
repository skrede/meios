#ifndef HPP_GUARD_MEIOS_UNIT_SDF_FIXTURE_H
#define HPP_GUARD_MEIOS_UNIT_SDF_FIXTURE_H

#include <meios/io.h>
#include <meios/sdf.h>
#include <meios/model.h>

#include <meios/diagnostic/capturing_log_sink.h>

#include <string>
#include <vector>
#include <cstddef>
#include <optional>
#include <algorithm>
#include <filesystem>
#include <functional>
#include <string_view>

namespace
{

// Keeps what it is given without judging it: the library's recorders judge topology, and links no joint connects fail that.
struct sdf_recorder
{
    std::vector<std::string> calls;
    std::vector<meios::link<double>> links;
    std::vector<meios::robot_info> robots;
    std::vector<meios::extension> extensions;

    void on_robot(const meios::robot_info &robot)
    {
        calls.push_back("robot " + robot.name);
        robots.push_back(robot);
    }

    void on_material(const meios::material<double> &mat)
    {
        calls.push_back("material " + mat.name);
    }

    void on_link(const meios::link<double> &node)
    {
        calls.push_back("link " + node.name);
        links.push_back(node);
    }

    void on_joint(const meios::joint<double> &edge)
    {
        calls.push_back("joint " + edge.name);
    }

    void on_extension(const meios::extension &item)
    {
        calls.push_back("extension " + item.local);
        extensions.push_back(item);
    }

    void finish()
    {
        calls.push_back("finish");
    }
};

struct sdf_reading
{
    sdf_recorder sink;
    std::size_t errors;
    meios::completeness claims;
    std::vector<meios::captured_diagnostic> records;
};

struct sdf_setup
{
    sdf_setup()
            : strict(meios::strictness::fail)
            , plugins(meios::plugin_policy::refuse)
            , on_missing(meios::missing_asset::warn)
            , document("inline.sdf")
            , log()
            , sources()
            , package_roots()
    {
    }

    meios::strictness strict;
    meios::plugin_policy plugins;
    meios::missing_asset on_missing;
    std::filesystem::path document;
    std::optional<std::reference_wrapper<meios::log_sink>> log;
    std::optional<std::reference_wrapper<meios::source_stack>> sources;
    std::vector<std::filesystem::path> package_roots;
};

// One parser over one context, for a test that reads more than once through it.
class sdf_session
{
public:
    explicit sdf_session(const sdf_setup &setup)
            : m_silent()
            , m_log(setup.log ? setup.log->get() : m_silent)
            , m_own()
            , m_context{setup.sources ? setup.sources->get() : m_own,
                        m_log,
                        setup.on_missing,
                        setup.plugins,
                        setup.strict,
                        setup.document,
                        meios::completeness::none,
                        setup.package_roots}
            , m_parser(m_context)
    {
    }

    sdf_session(const sdf_session &)            = delete;
    sdf_session &operator=(const sdf_session &) = delete;

    sdf_reading read(std::string_view text)
    {
        const std::size_t mark = m_log.size();
        sdf_recorder sink;
        m_parser.parse(text, sink);
        const std::vector<meios::captured_diagnostic> records = m_log.records(mark);
        return {sink, m_log.errors(mark), meios::claims_from(records) & ~m_context.withheld, records};
    }

private:
    meios::log_sink m_silent;
    meios::capturing_log_sink m_log;
    meios::source_stack m_own;
    meios::sdf_context m_context;
    meios::basic_parser<meios::sdf_reader> m_parser;
};

inline sdf_reading read_sdf(std::string_view text, const sdf_setup &setup = {})
{
    return sdf_session(setup).read(text);
}

inline std::size_t coded(const sdf_reading &result, meios::diagnostic_code code, std::string_view naming = {})
{
    return static_cast<std::size_t>(std::ranges::count_if(result.records, [&](const meios::captured_diagnostic &one)
                                                          { return one.code == code && one.loc.line > 0 && one.message.find(naming) != std::string::npos; }));
}

inline std::string_view spelled(meios::extension_owner owner)
{
    constexpr std::string_view names[] = {"robot", "material", "link", "joint", "visual", "collision", "inertial", "frame"};
    return names[static_cast<std::size_t>(owner)];
}

// Written as `local @ owner:name:index:path`, so a mismatch prints the whole anchor.
inline std::vector<std::string> placed(const sdf_reading &result)
{
    std::vector<std::string> out;
    for(const meios::extension &item : result.sink.extensions)
        out.push_back(item.local + " @ " + std::string(spelled(item.anchor.owner)) + ':' + item.anchor.name + ':' + std::to_string(item.anchor.index) + ':' + item.anchor.path);
    return out;
}

inline bool parsed_whole(const sdf_reading &result)
{
    return meios::has(result.claims, meios::completeness::parsed);
}

const std::string whole_inertial = "<inertial><mass>1</mass><inertia><ixx>1</ixx><ixy>0</ixy><ixz>0</ixz><iyy>1</iyy><iyz>0</iyz><izz>1</izz></inertia></inertial>";
const std::string whole_geometry = "<geometry><box><size>1 1 1</size></box></geometry>";

inline std::string in_sdf(const std::string &body)
{
    return "<sdf version=\"1.12\" xmlns:sim=\"urn:sim\">" + body + "</sdf>";
}

inline std::string in_model(const std::string &body)
{
    return in_sdf("<model name=\"arm\">" + body + "</model>");
}

inline std::string in_link(const std::string &body)
{
    return in_model("<link name=\"base\">" + body + "</link>");
}

}

#endif
