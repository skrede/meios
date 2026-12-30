#ifndef HPP_GUARD_MEIOS_UNIT_LOOP_SINKS_H
#define HPP_GUARD_MEIOS_UNIT_LOOP_SINKS_H

#include <meios/model.h>

#include <meios/bundle/replay.h>

#include <string>
#include <vector>

namespace
{

using notes = std::vector<std::string>;

// The sinks and the log note into one list, so it also says whether a record came before a call.
struct plain_sink
{
    notes &told;

    void on_robot(const meios::robot_info &robot)
    {
        told.push_back("robot " + robot.name);
    }

    void on_material(const meios::material<double> &mat)
    {
        told.push_back("material " + mat.name);
    }

    void on_link(const meios::link<double> &node)
    {
        told.push_back("link " + node.name);
    }

    void on_joint(const meios::joint<double> &edge)
    {
        told.push_back((edge.closes_loop ? "closing joint " : "joint ") + edge.name);
    }

    void finish()
    {
        told.emplace_back("finish");
    }
};

struct misspelled_sink : plain_sink
{
    void on_loops(const meios::loop_constraint<double> &)
    {
        told.emplace_back("loops");
    }
};

struct loop_sink : plain_sink
{
    void on_loop(const meios::loop_constraint<double> &item)
    {
        told.push_back("loop " + item.joint);
    }
};

class told_log final : public meios::log_sink
{
public:
    explicit told_log(notes &told)
            : m_told(told)
    {
    }

    using meios::log_sink::log;

    void log(meios::level lvl, meios::diagnostic_code code, const meios::source_location &at, const std::string &message) override
    {
        const std::string place = at.file.empty() ? "" : " at " + at.file.generic_string() + ':' + std::to_string(at.line);
        m_told.push_back(std::string(meios::to_string(lvl)) + ' ' + std::string(meios::to_string(code)) + place + ": " + message);
    }

private:
    notes &m_told;
};

struct outcome
{
    bool delivered;
    notes told;

    bool operator==(const outcome &) const = default;
};

template<typename Sink>
outcome replay_modeled(const meios::model<double> &robot)
{
    outcome out{};
    Sink sink{{out.told}};
    told_log log(out.told);
    out.delivered = meios::replay_model(robot, sink, log);
    return out;
}

template<typename Sink, typename Robot>
outcome replay_logged(const Robot &robot)
{
    outcome out{};
    Sink sink{{out.told}};
    told_log log(out.told);
    out.delivered = meios::replay(robot, sink, log);
    return out;
}

template<typename Sink, typename Robot>
outcome replay_silent(const Robot &robot)
{
    outcome out{};
    Sink sink{{out.told}};
    out.delivered = meios::replay(robot, sink);
    return out;
}

inline notes ended_by(notes calls, const notes &last)
{
    calls.insert(calls.end(), last.begin(), last.end());
    return calls;
}

// The one record of a model that is refused; a place is written `file:line`.
inline std::string refusal(const std::string &loops, const std::string &place = {})
{
    return "error undelivered_data" + (place.empty() ? "" : " at " + place) + ": the model closes " + loops + ", and the sink has no on_loop, so nothing was delivered";
}

inline bool untouched(const meios::tree<double> &recorded)
{
    return recorded.name.empty() && recorded.links.empty() && recorded.joints.empty() && recorded.materials.empty() && recorded.parent_of.empty();
}

}

#endif
