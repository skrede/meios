#ifndef HPP_GUARD_MEIOS_UNIT_URDF_EXTENSION_PROBE_H
#define HPP_GUARD_MEIOS_UNIT_URDF_EXTENSION_PROBE_H

#include <meios/io.h>
#include <meios/urdf.h>
#include <meios/model.h>
#include <meios/xacro.h>

#include <meios/diagnostic/capturing_log_sink.h>

#include <string>
#include <vector>
#include <cstddef>
#include <algorithm>
#include <string_view>

namespace
{

struct reading
{
    meios::model<double> robot;
    std::vector<meios::captured_diagnostic> records;
};

inline reading read_text(const std::string &text, meios::strictness strict = meios::strictness::fail)
{
    meios::log_sink silent;
    meios::capturing_log_sink log{silent};
    meios::source_stack sources;
    meios::core_evaluator eval;
    meios::parse_context context{sources, eval, log, meios::missing_asset::warn, meios::topology_policy::warn, meios::material_policy::warn, strict, "inline.urdf"};
    meios::world_recorder recorder(log, meios::topology_policy::warn);
    meios::basic_parser<meios::urdf_reader> parser(context);
    parser.parse(text, recorder);
    return {recorder.take_model(), log.records()};
}

inline std::size_t coded(const reading &result, meios::diagnostic_code code, std::string_view naming = {})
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
inline std::vector<std::string> placed(const reading &result)
{
    std::vector<std::string> out;
    for(const meios::extension &item : result.robot.extensions)
        out.push_back(item.local + " @ " + std::string(spelled(item.anchor.owner)) + ':' + item.anchor.name + ':' + std::to_string(item.anchor.index) + ':' + item.anchor.path);
    return out;
}

inline std::string in_robot(const std::string &body)
{
    return "<robot name=\"r\" xmlns:sim=\"urn:sim\">" + body + "</robot>";
}

inline std::string in_link(const std::string &body)
{
    return in_robot("<link name=\"base_link\">" + body + "</link>");
}

}

#endif
