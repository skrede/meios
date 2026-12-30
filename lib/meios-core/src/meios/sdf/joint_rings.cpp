#include "joint_rings.h"

#include <limits>
#include <vector>
#include <cstddef>
#include <utility>
#include <algorithm>

namespace meios::detail
{

namespace
{

constexpr std::size_t unset = std::numeric_limits<std::size_t>::max();

// Tarjan's algorithm for strongly connected components. It keeps the path in a stack of its own, since a chain of joints is as
// long as the document likes and recursion would overflow.
class component_search
{
public:
    explicit component_search(std::vector<std::vector<std::size_t>> children)
            : m_met(0)
            , m_open()
            , m_path()
            , m_next(children.size(), 0)
            , m_group(children.size(), unset)
            , m_order(children.size(), unset)
            , m_lowest(children.size(), unset)
            , m_children(std::move(children))
    {
    }

    // Two links have the same answer if each leads to the other one.
    std::vector<std::size_t> groups()
    {
        for(std::size_t start = 0; start < m_children.size(); ++start)
        {
            if(m_order[start] == unset)
                enter(start);
            while(!m_path.empty())
                advance(m_path.back());
        }
        return std::move(m_group);
    }

private:
    std::size_t m_met;
    std::vector<std::size_t> m_open;
    std::vector<std::size_t> m_path;
    std::vector<std::size_t> m_next;
    std::vector<std::size_t> m_group;
    std::vector<std::size_t> m_order;
    std::vector<std::size_t> m_lowest;
    std::vector<std::vector<std::size_t>> m_children;

    void enter(std::size_t link)
    {
        m_order[link]  = m_met;
        m_lowest[link] = m_met++;
        m_open.push_back(link);
        m_path.push_back(link);
    }

    void advance(std::size_t link)
    {
        if(m_next[link] == m_children[link].size())
            return leave(link);
        const std::size_t child = m_children[link][m_next[link]++];
        if(m_order[child] == unset)
            enter(child);
        else if(m_group[child] == unset)
            m_lowest[link] = std::min(m_lowest[link], m_order[child]);
    }

    void leave(std::size_t link)
    {
        m_path.pop_back();
        if(!m_path.empty())
            m_lowest[m_path.back()] = std::min(m_lowest[m_path.back()], m_lowest[link]);
        if(m_lowest[link] != m_order[link])
            return;
        while(m_group[link] == unset)
        {
            m_group[m_open.back()] = link;
            m_open.pop_back();
        }
    }
};

}

std::vector<bool> sdf_joints_on_rings(std::size_t count, const std::vector<sdf_joint_ends> &joints)
{
    std::vector<std::vector<std::size_t>> children(count);
    for(const auto &[joint, parent, child] : joints)
        children[parent].push_back(child);
    const std::vector<std::size_t> groups = component_search(std::move(children)).groups();

    std::vector<bool> out(count, false);
    for(const auto &[joint, parent, child] : joints)
        out[joint] = parent != child && groups[parent] == groups[child];
    return out;
}

}
