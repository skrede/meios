#ifndef HPP_GUARD_MEIOS_UNIT_SDF_FIXTURE_H
#define HPP_GUARD_MEIOS_UNIT_SDF_FIXTURE_H

#include "sdf_recorder.h"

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

struct sdf_reading
{
    sdf_recorder sink;
    std::size_t errors;
    meios::completeness claims;
    std::vector<meios::captured_diagnostic> records;
    // The warnings for links that nothing holds, which are not in records: nearly every document of these tests has one.
    std::vector<meios::captured_diagnostic> free_roots;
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
        parse(text, sink);
        std::vector<meios::captured_diagnostic> records = m_log.records(mark);
        const auto free =
                std::ranges::stable_partition(records, [](const meios::captured_diagnostic &one) { return one.code != meios::diagnostic_code::undelivered_data || one.loc.line == 0; });
        const std::vector<meios::captured_diagnostic> free_roots(free.begin(), free.end());
        records.erase(free.begin(), free.end());
        return {sink, m_log.errors(mark), meios::claims_from(records) & ~m_context.withheld, records, free_roots};
    }

    template<typename Sink>
    void parse(std::string_view text, Sink &sink)
    {
        m_parser.parse(text, sink);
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

inline std::string in_joint(const std::string &body, const std::string &type = "fixed")
{
    return in_model("<link name=\"base\"/><link name=\"arm\"/><joint name=\"elbow\" type=\"" + type + "\"><parent>base</parent><child>arm</child>" + body + "</joint>");
}

}

#endif
