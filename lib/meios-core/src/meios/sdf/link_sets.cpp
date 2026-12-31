#include "link_sets.h"

#include <vector>
#include <cstddef>
#include <numeric>

namespace meios::detail
{

sdf_link_sets::sdf_link_sets(std::size_t count)
        : m_next(count)
{
    std::iota(m_next.begin(), m_next.end(), std::size_t{0});
}

bool sdf_link_sets::joined(std::size_t one, std::size_t other)
{
    return last_of(one) == last_of(other);
}

bool sdf_link_sets::join(std::size_t above, std::size_t below)
{
    const std::size_t to   = last_of(above);
    const std::size_t from = last_of(below);
    m_next[from]           = to;
    return from != to;
}

// Halves the path as it goes, so that a chain of any length stays cheap to follow.
std::size_t sdf_link_sets::last_of(std::size_t link)
{
    while(m_next[link] != link)
    {
        m_next[link] = m_next[m_next[link]];
        link         = m_next[link];
    }
    return link;
}

}
