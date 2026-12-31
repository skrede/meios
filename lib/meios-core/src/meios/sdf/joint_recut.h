#ifndef HPP_GUARD_MEIOS_SDF_JOINT_RECUT_H
#define HPP_GUARD_MEIOS_SDF_JOINT_RECUT_H

#include "link_sets.h"

#include <vector>
#include <cstddef>
#include <optional>

namespace meios::detail
{

// The joints that hold the links of a set, if a tree is grown through all of them from the first link that leads to the others.
// Preferred is one that does so without a marked joint to a ring that an unmarked joint enters from outside, and then one whose
// own ring no unmarked joint enters. The tree always takes the first joint that leads from a link of it to one outside: a marked
// joint only where no unmarked one does, and among those one to links that no unmarked joint leads to before any other. If there
// is a cut in which no unmarked joint closes a loop that a marked one could close, the cut is such a one.
class sdf_joint_recut
{
public:
    // No joint may have both ends on one link.
    sdf_joint_recut(std::size_t count, const std::vector<sdf_joint_ends> &unmarked, const std::vector<sdf_joint_ends> &marked);

    // The same for two links if joints join them, whichever way they lead.
    std::size_t set_of(std::size_t link);

    // False if no link of the set leads to all others, so that a joint would have to be turned round.
    bool possible(std::size_t link);

    // Nothing for the link that the tree starts from.
    std::optional<std::size_t> holder(std::size_t link) const;

private:
    sdf_link_sets m_sets;
    std::vector<std::optional<std::size_t>> m_start;
    std::vector<std::optional<std::size_t>> m_holder;

    void start_where(const std::vector<sdf_joint_ends> &joints, const std::vector<bool> &entered);

    void grow(const std::vector<sdf_joint_ends> &joints);
};

}

#endif
