#ifndef HPP_GUARD_MEIOS_PROPERTY_SDF_MODEL_TEXT_H
#define HPP_GUARD_MEIOS_PROPERTY_SDF_MODEL_TEXT_H

#include "sdf_model_truth.h"

#include "../unit/sdf_fixture.h"

#include <rapidcheck.h>

#include <cmath>
#include <limits>
#include <locale>
#include <string>
#include <vector>
#include <cstddef>
#include <numbers>
#include <sstream>
#include <utility>
#include <algorithm>
#include <initializer_list>

namespace
{

inline std::string numbers(std::initializer_list<double> all)
{
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out.precision(std::numeric_limits<double>::max_digits10);
    for(const double one : all)
        out << one << ' ';
    return out.str();
}

// Leaves out the yaw at a pitch of a quarter turn, where only its sum with the roll, or its difference, is determined.
inline meios::rpy<double> angles_of(const matrix &turn)
{
    const double level = std::hypot(turn[0][0], turn[1][0]);
    const double yaw   = level < 1e-14 ? 0.0 : std::atan2(turn[1][0], turn[0][0]);
    const matrix rest  = product(about_z(-yaw), turn);
    return {std::atan2(-rest[1][2], rest[1][1]), std::atan2(-turn[2][0], level), yaw};
}

inline std::string quaternion_of(const meios::rpy<double> &angles)
{
    const double cr = std::cos(angles.roll / 2.0);
    const double sr = std::sin(angles.roll / 2.0);
    const double cp = std::cos(angles.pitch / 2.0);
    const double sp = std::sin(angles.pitch / 2.0);
    const double cy = std::cos(angles.yaw / 2.0);
    const double sy = std::sin(angles.yaw / 2.0);
    return numbers({sr * cp * cy - cr * sp * sy, cr * sp * cy + sr * cp * sy, cr * cp * sy - sr * sp * cy, cr * cp * cy + sr * sp * sy});
}

// In any of the three spellings of a rotation. A pose without a frame to name is measured in the default one.
inline std::string pose_text(const placement &at, const std::string &frame = {})
{
    if(frame.empty() && at == still && *rc::gen::arbitrary<bool>())
        return {};
    const std::string named = frame.empty() ? std::string("<pose") : "<pose relative_to=\"" + frame + '"';
    const std::string shift = numbers({at.shift.x, at.shift.y, at.shift.z});
    const auto [r, p, y]    = angles_of(at.turn);
    constexpr double unit   = 180.0 / std::numbers::pi;
    switch(*rc::gen::element(0, 1, 2))
    {
        case 0:
            return named + '>' + shift + numbers({r, p, y}) + "</pose>";
        case 1:
            return named + " degrees=\"true\">" + shift + numbers({r * unit, p * unit, y * unit}) + "</pose>";
        default:
            return named + " rotation_format=\"quat_xyzw\">" + shift + quaternion_of({r, p, y}) + "</pose>";
    }
}

// Writes each pose in a frame drawn for it. Every frame gets a rank, and is measured only in those below its own, so that
// no cycle arises.
class model_writer
{
public:
    explicit model_writer(const model_truth &truth)
            : m_truth(truth)
            , m_rank(truth.frames.size(), 0)
    {
        for(std::size_t at = 1; at < m_rank.size(); ++at)
            m_rank[at] = drawn_count(1, m_rank.size() + 1);
    }

    std::string text() const
    {
        std::vector<std::string> parts;
        for(const link_truth &one : m_truth.links)
            parts.push_back(link(one));
        for(const joint_truth &one : m_truth.joints)
            parts.push_back(joint(one));
        for(const mark_truth &one : m_truth.marks)
            parts.push_back("<frame name=\"" + m_truth.frames[one.at].name + "\" attached_to=\"" + m_truth.frames[one.attached].name + "\">" + pose(one.at, one.attached) + "</frame>");
        std::string body = m_truth.pose ? pose_text(*m_truth.pose) : std::string();
        for(std::size_t left = parts.size(); left > 0; --left)
        {
            std::swap(parts[left - 1], parts[drawn_count(0, left)]);
            body += '\n' + parts[left - 1];
        }
        return in_model(body + '\n');
    }

private:
    const model_truth &m_truth;
    std::vector<std::size_t> m_rank;

    std::string measured(const placement &place, std::size_t otherwise, const std::vector<std::size_t> &open) const
    {
        if(std::ranges::find(open, otherwise) != open.end() && *rc::gen::arbitrary<bool>())
            return pose_text(relative(m_truth.frames[otherwise].place, place));
        const frame_truth &in = m_truth.frames[*rc::gen::elementOf(open)];
        return pose_text(relative(in.place, place), in.name);
    }

    std::vector<std::size_t> below(std::size_t rank) const
    {
        std::vector<std::size_t> out;
        for(std::size_t at = 0; at < m_rank.size(); ++at)
            if(m_rank[at] < rank)
                out.push_back(at);
        return out;
    }

    std::string pose(std::size_t at, std::size_t otherwise) const
    {
        return measured(m_truth.frames[at].place, otherwise, below(m_rank[at]));
    }

    std::string link(const link_truth &one) const
    {
        const std::vector<std::size_t> all = below(m_rank.size() + 2);
        const std::string inertial         = "<inertial>" + pose_text(relative(m_truth.frames[one.at].place, one.inertial)) + whole_inertial.substr(std::string("<inertial>").size());
        return "<link name=\"" + m_truth.frames[one.at].name + "\">" + pose(one.at, model_frame) + inertial + "<visual name=\"shell\">" + measured(one.visual, one.at, all) +
                whole_geometry + "</visual><collision name=\"hull\">" + measured(one.collision, one.at, all) + whole_geometry + "</collision></link>";
    }

    std::string axis(const joint_truth &one) const
    {
        const bool plain          = *rc::gen::arbitrary<bool>();
        const frame_truth &in     = m_truth.frames[plain ? one.at : *rc::gen::elementOf(below(m_rank.size() + 2))];
        const auto [x, y, z]      = turned(transposed(in.place.turn), one.axis);
        const std::string written = plain ? std::string() : " expressed_in=\"" + in.name + '"';
        return "<axis><xyz" + written + '>' + numbers({x, y, z}) + "</xyz></axis>";
    }

    std::string joint(const joint_truth &one) const
    {
        const std::string parent = one.parent ? m_truth.frames[*one.parent].name : std::string("world");
        return "<joint name=\"" + m_truth.frames[one.at].name + "\" type=\"" + one.type + "\"><parent>" + parent + "</parent><child>" + m_truth.frames[one.end].name + "</child>" +
                (one.moves() ? axis(one) : std::string()) + pose(one.at, one.end) + "</joint>";
    }
};

}

#endif
