#include "showing_record_sink.h"

#include "meios/records/authored_pose.h"

#include "meios/diagnostic/source_location.h"

#include <vector>
#include <optional>
#include <functional>

namespace meios::detail
{

namespace
{

void show(source_location &at, const shown_names &names)
{
    at = names.location(at);
}

void show(std::optional<source_location> &at, const shown_names &names)
{
    if(at)
        show(*at, names);
}

void show(std::optional<authored_pose<>> &pose, const shown_names &names)
{
    if(pose)
        show(pose->loc, names);
}

void show(std::vector<extension_attribute> &attributes, const shown_names &names)
{
    for(extension_attribute &each : attributes)
        show(each.loc, names);
}

// The depth is the document's, so the tree is walked without recursion.
void show(std::vector<extension_node> &children, const shown_names &names)
{
    std::vector<std::reference_wrapper<extension_node>> waiting(children.begin(), children.end());
    while(!waiting.empty())
    {
        extension_node &node = waiting.back();
        waiting.pop_back();
        show(node.loc, names);
        show(node.attributes, names);
        waiting.insert(waiting.end(), node.children.begin(), node.children.end());
    }
}

template<typename Record>
Record placed(Record record, const shown_names &names)
{
    show(record.origin_loc, names);
    show(record.authored, names);
    return record;
}

}

showing_record_sink::showing_record_sink(const source_stack &sources, erased_sink &inner)
        : m_inner(inner)
        , m_names(sources)
{
}

bool showing_record_sink::accepts_loops() const
{
    return m_inner.accepts_loops();
}

void showing_record_sink::on_robot(const robot_info &robot)
{
    m_inner.on_robot(robot);
}

void showing_record_sink::on_material(const material<double> &mat)
{
    m_inner.on_material(mat);
}

void showing_record_sink::on_link(const link<double> &node)
{
    link<double> shown = placed(node, m_names);
    if(shown.body)
        show(shown.body->authored, m_names);
    for(visual<double> &each : shown.visuals)
        show(each.authored, m_names);
    for(collision<double> &each : shown.collisions)
        show(each.authored, m_names);
    m_inner.on_link(shown);
}

void showing_record_sink::on_joint(const joint<double> &edge)
{
    m_inner.on_joint(placed(edge, m_names));
}

void showing_record_sink::on_frame(const frame<double> &item)
{
    m_inner.on_frame(placed(item, m_names));
}

void showing_record_sink::on_extension(const extension &item)
{
    extension shown = item;
    show(shown.loc, m_names);
    show(shown.attributes, m_names);
    show(shown.children, m_names);
    m_inner.on_extension(shown);
}

void showing_record_sink::on_floating_root(const floating_root<double> &item)
{
    m_inner.on_floating_root(placed(item, m_names));
}

void showing_record_sink::on_loop(const loop_constraint<double> &item)
{
    m_inner.on_loop(item);
}

void showing_record_sink::finish()
{
    m_inner.finish();
}

}
