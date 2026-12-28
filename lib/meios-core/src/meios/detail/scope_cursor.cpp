#include "scope_cursor.h"

#include <pugixml.hpp>

#include <vector>
#include <cstddef>
#include <algorithm>

namespace meios::detail
{

namespace_scope &scope_cursor::at(pugi::xml_node host)
{
    std::vector<pugi::xml_node> chain;
    for(pugi::xml_node at = host; at.type() == pugi::node_element; at = at.parent())
        chain.insert(chain.begin(), at);
    const auto same = [](const level &one, pugi::xml_node other) { return one.element == other; };
    const auto left = std::mismatch(m_open.begin(), m_open.end(), chain.begin(), chain.end(), same).first;
    if(left != m_open.end())
        m_scope.leave(left->mark);
    m_open.erase(left, m_open.end());
    std::vector<declaration_report> faults;
    for(std::size_t next = m_open.size(); next < chain.size(); ++next)
        m_open.push_back({chain[next], m_scope.enter(chain[next], false, faults)});
    return m_scope;
}

}
