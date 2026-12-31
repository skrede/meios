#include "joint_recut.h"
#include "joint_rings.h"

#include <queue>
#include <vector>
#include <cstddef>
#include <optional>
#include <algorithm>
#include <functional>

namespace meios::detail
{

namespace
{

// Tells of each link whether a joint leads from outside to its ring, which is the link alone if it is on none.
std::vector<bool> entered_from_outside(const std::vector<std::size_t> &rings, const std::vector<sdf_joint_ends> &joints)
{
    std::vector<bool> ring_entered(rings.size(), false);
    for(const auto &[joint, parent, child] : joints)
        if(rings[parent] != rings[child])
            ring_entered[rings[child]] = true;
    std::vector<bool> out;
    for(const std::size_t ring : rings)
        out.push_back(ring_entered[ring]);
    return out;
}

// The places of the joints that lead from each link.
std::vector<std::vector<std::size_t>> leaving_each(std::size_t count, const std::vector<sdf_joint_ends> &joints)
{
    std::vector<std::vector<std::size_t>> out(count);
    for(std::size_t at = 0; at < joints.size(); ++at)
        out[joints[at].parent].push_back(at);
    return out;
}

}

sdf_joint_recut::sdf_joint_recut(std::size_t count, const std::vector<sdf_joint_ends> &unmarked, const std::vector<sdf_joint_ends> &marked)
        : m_sets(count)
        , m_start(count)
        , m_holder(count)
{
    std::vector<sdf_joint_ends> joints = unmarked;
    joints.insert(joints.end(), marked.begin(), marked.end());
    for(const sdf_joint_ends &one : joints)
        m_sets.join(one.parent, one.child);

    const std::vector<bool> entered = entered_from_outside(sdf_rings(count, unmarked), unmarked);
    const auto beyond               = std::stable_partition(joints.begin() + static_cast<std::ptrdiff_t>(unmarked.size()), joints.end(),
                                                            [&entered](const sdf_joint_ends &one) { return !entered[one.child]; });
    start_where(joints, entered);
    start_where({joints.begin(), beyond}, entered);
    grow(joints);
}

std::size_t sdf_joint_recut::set_of(std::size_t link)
{
    return m_sets.last_of(link);
}

bool sdf_joint_recut::possible(std::size_t link)
{
    return m_start[m_sets.last_of(link)].has_value();
}

std::optional<std::size_t> sdf_joint_recut::holder(std::size_t link) const
{
    return m_holder[link];
}

// Sets the start of each set in which these joints lead from one link to all others, and leaves that of any other set as it is.
void sdf_joint_recut::start_where(const std::vector<sdf_joint_ends> &joints, const std::vector<bool> &entered)
{
    const std::vector<std::size_t> rings = sdf_rings(m_start.size(), joints);
    const std::vector<bool> led_to       = entered_from_outside(rings, joints);
    std::vector<std::optional<std::size_t>> first(m_start.size());
    std::vector<bool> several(m_start.size(), false);
    for(std::size_t link = 0; link < rings.size(); ++link)
    {
        const std::size_t set = m_sets.last_of(link);
        if(led_to[link])
            continue;
        several[set] = several[set] || (first[set] && rings[*first[set]] != rings[link]);
        if(!first[set] || (entered[*first[set]] && !entered[link]))
            first[set] = link;
    }
    for(std::size_t set = 0; set < first.size(); ++set)
        if(first[set] && !several[set])
            m_start[set] = first[set];
}

void sdf_joint_recut::grow(const std::vector<sdf_joint_ends> &joints)
{
    const std::vector<std::vector<std::size_t>> leaving = leaving_each(m_holder.size(), joints);
    std::vector<bool> reached(m_holder.size(), false);
    std::priority_queue<std::size_t, std::vector<std::size_t>, std::greater<>> next;
    const auto reach = [&](std::size_t link)
    {
        reached[link] = true;
        for(const std::size_t at : leaving[link])
            next.push(at);
    };
    for(const std::optional<std::size_t> &start : m_start)
        if(start)
            reach(*start);
    while(!next.empty())
    {
        const auto [joint, parent, child] = joints[next.top()];
        next.pop();
        if(reached[child])
            continue;
        m_holder[child] = joint;
        reach(child);
    }
}

}
