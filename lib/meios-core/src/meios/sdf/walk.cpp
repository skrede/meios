#include "walk.h"

#include "meios/detail/scope_cursor.h"

#include <pugixml.hpp>

#include <set>
#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <functional>
#include <string_view>

namespace meios::detail
{

namespace
{

class sdf_walk
{
    // The anchor of what the element holds stands here once, not beside each child: names are as long as a document likes.
    struct level
    {
        std::reference_wrapper<const sdf_element> row;
        pugi::xml_node next;
        bool delivered;
        extension_anchor anchor;
    };

public:
    explicit sdf_walk(const sdf_input &in)
            : m_in(in)
            , m_scopes()
            , m_open()
            , m_walked{{}, {}, {}, true}
    {
    }

    sdf_walked run(pugi::xml_node root)
    {
        enter(root, sdf_root(), false, {extension_owner::robot, {}, 0, {}});
        while(!m_open.empty())
        {
            const pugi::xml_node child = m_open.back().next;
            if(!child)
            {
                m_open.pop_back();
                continue;
            }
            m_open.back().next = child.next_sibling();
            if(child.type() == pugi::node_element)
                take(child);
        }
        return std::move(m_walked);
    }

private:
    const sdf_input &m_in;
    scope_cursor m_scopes;
    std::vector<level> m_open;
    sdf_walked m_walked;

    void take(pugi::xml_node element)
    {
        const level &host    = m_open.back();
        const sdf_class kind = classify_sdf_child(host.row, element, m_scopes);
        if(kind == sdf_class::read || kind == sdf_class::sensor || kind == sdf_class::unread)
            take_known(element, kind, *find_sdf_child(host.row, element.name()));
        else if(host.delivered && kind == sdf_class::unknown)
            warn_sdf_kept(element, m_in);
        else if(!host.delivered && kind == sdf_class::foreign)
            m_walked.found.push_back({element, {}, host.anchor});
        else if(!host.delivered)
            warn_sdf_dropped(element, kind, m_in);
    }

    void take_known(pugi::xml_node element, sdf_class kind, const sdf_child &place)
    {
        const level &host = m_open.back();
        if(!host.delivered && kind == sdf_class::read)
            return enter(element, sdf_element_of(place), false, keep(element, host.anchor));
        if(!host.delivered && (kind == sdf_class::sensor || !writes_only_sdf_defaults(element, place)))
        {
            if(kind == sdf_class::unread)
                warn_sdf_unread(element, m_in);
            m_walked.found.push_back({element, {}, host.anchor});
        }
        enter(element, sdf_element_of(place), true, {});
    }

    void enter(pugi::xml_node element, const sdf_element &row, bool delivered, extension_anchor anchor)
    {
        ignore_sdf_declarations(element, delivered, m_in);
        judge_attributes(element, row, delivered, anchor);
        m_open.push_back({row, element.first_child(), delivered, std::move(anchor)});
    }

    // The anchor of what the element holds.
    extension_anchor keep(pugi::xml_node element, const extension_anchor &above)
    {
        const std::string_view name = element.name();
        if(name == "model")
        {
            m_walked.model = element;
            return above;
        }
        if(name == "link")
        {
            m_walked.links.push_back({element, {}});
            return {extension_owner::link, element.attribute("name").value(), 0, {}};
        }
        if(name == "inertial" || name == "visual" || name == "collision")
            return keep_part(element, name, above.name);
        return {above.owner, above.name, above.index, above.path.empty() ? element.name() : above.path + '/' + element.name()};
    }

    extension_anchor keep_part(pugi::xml_node element, std::string_view name, const std::string &link)
    {
        kept_elements &kept = m_walked.links.back().kept;
        if(name == "inertial")
        {
            kept.inertial = element;
            return {extension_owner::inertial, link, 0, {}};
        }
        std::vector<pugi::xml_node> &alike = name == "visual" ? kept.visuals : kept.collisions;
        alike.push_back(element);
        return {name == "visual" ? extension_owner::visual : extension_owner::collision, link, static_cast<std::uint32_t>(alike.size() - 1), {}};
    }

    // Of an attribute written twice, which only a permissive load gets this far, the first counts.
    void judge_attributes(pugi::xml_node element, const sdf_element &row, bool delivered, const extension_anchor &anchor)
    {
        std::vector<sdf_noted> noted;
        std::set<std::string_view> seen;
        std::size_t position = 0;
        for(pugi::xml_attribute attr : element.attributes())
        {
            const sdf_noted one{attr, position++, classify_sdf_attribute(row, element, attr, m_scopes)};
            if(!seen.insert(attr.name()).second || one.kind == sdf_attribute_class::read || one.kind == sdf_attribute_class::declaration)
                continue;
            if(!delivered && (one.kind == sdf_attribute_class::foreign || one.kind == sdf_attribute_class::unread))
                m_walked.found.push_back({element, attr, anchor});
            if(delivered ? one.kind == sdf_attribute_class::unknown : one.kind != sdf_attribute_class::foreign)
                noted.push_back(one);
        }
        warn_sdf_attributes(element, noted, delivered, m_in);
    }
};

}

sdf_walked walk_sdf(pugi::xml_node root, const sdf_input &in)
{
    return sdf_walk(in).run(root);
}

}
