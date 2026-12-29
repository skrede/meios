#include "walk.h"
#include "sdf_names.h"
#include "collector.h"

#include "meios/detail/scope_cursor.h"

#include <pugixml.hpp>

#include <set>
#include <string>
#include <vector>
#include <cstddef>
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
        // Only names the row lists, so its size is not the document's choice.
        std::set<std::string_view> seen;
    };

public:
    explicit sdf_walk(const sdf_input &in)
            : m_in(in)
            , m_arrives(true)
            , m_names()
            , m_scopes()
            , m_open()
            , m_walked{{}, {}, {}, {}, {}, true}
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
    // Of the delivered tree the walk is in.
    bool m_arrives;
    sdf_names m_names;
    scope_cursor m_scopes;
    std::vector<level> m_open;
    sdf_walked m_walked;

    void take(pugi::xml_node element)
    {
        level &host            = m_open.back();
        const sdf_class kind   = classify_sdf_child(host.row, element, host.delivered, m_scopes);
        const sdf_child *place = find_sdf_child(host.row, element.name());
        if(kind == sdf_class::plugin)
            m_walked.ok = settle_sdf_plugin(element, m_in) && m_walked.ok;
        else if(place != nullptr && repeats(host, element, *place))
            refuse_sdf_repeat(element, m_in, m_walked.ok);
        else if(kind == sdf_class::refused)
            refuse_sdf_element(element, m_in, m_walked.ok);
        else if(place != nullptr)
            take_known(element, kind, *place);
        else if(host.delivered && kind == sdf_class::unknown)
            warn_sdf_kept(element, m_arrives, m_in);
        else if(!host.delivered && kind == sdf_class::foreign)
            m_walked.found.push_back({element, {}, 0, host.anchor});
        else if(!host.delivered)
            warn_sdf_dropped(element, kind, m_in);
    }

    // sensor.sdf lists <camera> once, yet knows the type multicamera, whose sensors hold one for each camera.
    static bool repeats(level &host, pugi::xml_node element, const sdf_child &place)
    {
        const bool camera = place.name == "camera" && element.parent().name() == std::string_view("sensor");
        const bool once   = !camera && place.occurs != sdf_occurs::any && place.occurs != sdf_occurs::some;
        return once && !host.seen.insert(place.name).second;
    }

    void take_known(pugi::xml_node element, sdf_class kind, const sdf_child &place)
    {
        const level &host      = m_open.back();
        const sdf_element &row = sdf_element_of(place);
        if(!host.delivered && kind != sdf_class::unread)
            m_walked.ok = m_names.admit(element, m_in) && m_walked.ok;
        if(!host.delivered && kind == sdf_class::read && stays(element, row))
            return enter(element, row, false, keep_sdf_element(element, host.anchor, m_walked));
        if(!host.delivered && (kind != sdf_class::unread || !writes_only_sdf_defaults(element, place)))
        {
            m_arrives = sdf_surely_arrives(element);
            if(kind == sdf_class::unread)
                warn_sdf_unread(element, m_arrives, m_in);
            m_walked.found.push_back({element, {}, 0, host.anchor});
        }
        enter(element, row, true, {});
    }

    // One refused for its shape is entered as well, so that what it holds is reported.
    bool stays(pugi::xml_node element, const sdf_element &row)
    {
        const sdf_shape shape = judge_sdf_shape(element, row, m_in);
        m_walked.ok           = shape != sdf_shape::refuse && m_walked.ok;
        return shape != sdf_shape::leave_out;
    }

    void enter(pugi::xml_node element, const sdf_element &row, bool delivered, extension_anchor anchor)
    {
        ignore_sdf_declarations(element, delivered, m_in);
        judge_attributes(element, row, delivered, anchor);
        m_open.push_back({row, element.first_child(), delivered, std::move(anchor), {}});
    }

    // Of an attribute written twice, which only a permissive load gets this far, the first counts.
    void judge_attributes(pugi::xml_node element, const sdf_element &row, bool delivered, const extension_anchor &anchor)
    {
        if(!delivered)
            check_sdf_refused_attributes(element, m_in, m_walked.ok);
        std::vector<sdf_noted> noted;
        std::set<std::string_view> seen;
        std::size_t position = 0;
        for(pugi::xml_attribute attr : element.attributes())
        {
            const sdf_noted one{attr, position++, classify_sdf_attribute(row, element, attr, delivered, m_scopes)};
            if(!seen.insert(attr.name()).second || one.kind == sdf_attribute_class::read || one.kind == sdf_attribute_class::declaration)
                continue;
            if(!delivered && (one.kind == sdf_attribute_class::foreign || one.kind == sdf_attribute_class::unread))
                m_walked.found.push_back({element, attr, one.position, anchor});
            if(delivered ? one.kind == sdf_attribute_class::unknown : one.kind != sdf_attribute_class::foreign)
                noted.push_back(one);
        }
        if(delivered)
            return warn_sdf_kept_attributes(element, noted, m_arrives, m_in);
        warn_sdf_attributes(element, noted, m_in);
    }
};

}

sdf_walked walk_sdf(pugi::xml_node root, const sdf_input &in)
{
    return sdf_walk(in).run(root);
}

}
