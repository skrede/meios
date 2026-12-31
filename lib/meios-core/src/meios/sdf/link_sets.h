#ifndef HPP_GUARD_MEIOS_SDF_LINK_SETS_H
#define HPP_GUARD_MEIOS_SDF_LINK_SETS_H

#include <vector>
#include <cstddef>

namespace meios::detail
{

// The two links a joint leads between.
struct sdf_joint_ends
{
    std::size_t joint;
    std::size_t parent;
    std::size_t child;
};

// A union-find over the links and the world.
class sdf_link_sets
{
public:
    explicit sdf_link_sets(std::size_t count);

    bool joined(std::size_t one, std::size_t other);

    // False if the two were in one set already.
    bool join(std::size_t above, std::size_t below);

    // One link of the set, the same for all of them until the set is joined to another.
    std::size_t last_of(std::size_t link);

private:
    // Each link leads to another one of its set, and the last one to itself.
    std::vector<std::size_t> m_next;
};

}

#endif
