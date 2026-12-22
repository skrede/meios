#include "urdf_detail.h"
#include "capture_detail.h"

#include "meios/records/link.h"
#include "meios/records/extension.h"

#include "meios/detail/foreign_capture.h"

#include "meios/diagnostic/level.h"
#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/diagnostic_code.h"
#include "meios/diagnostic/source_location.h"

#include <pugixml.hpp>

#include <array>
#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <optional>
#include <algorithm>
#include <filesystem>
#include <string_view>

namespace meios::detail
{

namespace
{

struct host
{
    pugi::xml_node element;
    std::string path;
};

bool holds_owners(pugi::xml_node element)
{
    const std::string_view name = element.name();
    return name == "robot" || name == "link";
}

// The precedence read_geometry gives several shapes in one <geometry>.
pugi::xml_node shape_read(pugi::xml_node geometry)
{
    for(const char *shape : {"box", "cylinder", "sphere", "mesh"})
        if(const pugi::xml_node found = geometry.child(shape))
            return found;
    return {};
}

// The reader takes one element of each name and ignores a repeated one, with what it holds.
bool is_read(pugi::xml_node parent, pugi::xml_node child)
{
    return child == (parent.name() == std::string_view("geometry") ? shape_read(parent) : parent.child(child.name()));
}

std::string below(const std::string &path, const char *step)
{
    return path.empty() ? step : path + '/' + step;
}

}

extension_collector::extension_collector(std::string_view text, const std::filesystem::path &file, log_sink &log)
        : m_lines(text)
        , m_scopes()
        , m_input{text, m_lines, file, log}
        , m_found()
        , m_on_materials()
{
}

void extension_collector::collect(pugi::xml_node owner_element, extension_owner owner, const std::string &name, std::uint32_t index)
{
    walk(owner_element, {owner, name, index, {}}, {});
}

void extension_collector::collect_link(pugi::xml_node node, const link<double> &built, const kept_elements &kept)
{
    collect(node, extension_owner::link, built.name, 0);
    for(std::size_t at = 0; at < kept.visuals.size(); ++at)
        collect_visual(kept.visuals[at], built.visuals[at], built.name, static_cast<std::uint32_t>(at));
    for(std::size_t at = 0; at < kept.collisions.size(); ++at)
        collect(kept.collisions[at], extension_owner::collision, built.name, static_cast<std::uint32_t>(at));
    if(kept.inertial)
        collect(kept.inertial, extension_owner::inertial, built.name, 0);
}

std::vector<extension> extension_collector::sorted()
{
    std::ranges::stable_sort(m_found, {}, &located::offset);
    std::vector<extension> out;
    out.reserve(m_found.size());
    for(located &one : m_found)
        out.push_back(std::move(one.item));
    m_found.clear();
    return out;
}

void extension_collector::walk(pugi::xml_node owner_element, const extension_anchor &owner, pugi::xml_node apart)
{
    std::vector<host> open{{owner_element, {}}};
    while(!open.empty())
    {
        const host at = std::move(open.back());
        open.pop_back();
        deliver_attributes(at.element, {owner.owner, owner.name, owner.index, at.path});
        for(pugi::xml_node child : at.element.children())
        {
            if(child.type() != pugi::node_element)
                continue;
            const child_class kind = classify_child(at.element, child, m_scopes);
            if(kind == child_class::block || kind == child_class::foreign)
                deliver(child, kind, {owner.owner, owner.name, owner.index, at.path});
            else if(kind == child_class::standard && !holds_owners(at.element) && child != apart && is_read(at.element, child))
                open.push_back({child, below(at.path, child.name())});
        }
    }
}

void extension_collector::deliver(pugi::xml_node element, child_class kind, extension_anchor anchor)
{
    std::optional<extension_node> tree = capture_tree(element, m_scopes.at(element.parent()), m_input);
    if(!tree)
        return;
    if(kind == child_class::block)
        tree->ns.clear();
    m_found.push_back({element.offset_debug(),
                       {extension_kind::element, std::move(tree->ns), std::move(tree->local), std::move(tree->attributes), std::move(tree->children), std::move(tree->text),
                        std::move(tree->loc), std::move(anchor)}});
}

// Of an attribute written twice by one name, a permissive load reads the first, as it does for a URDF attribute.
void extension_collector::deliver_attributes(pugi::xml_node element, const extension_anchor &anchor)
{
    std::vector<source_location> places;
    std::size_t index = 0;
    for(pugi::xml_attribute attr : element.attributes())
    {
        const std::size_t position = index++;
        if(classify_attribute(element, attr, m_scopes) != attribute_class::foreign || element.attribute(attr.name()) != attr)
            continue;
        if(places.empty())
            places = attribute_locations(m_input, element);
        expanded_name name;
        m_scopes.at(element).attribute_name(attr.name(), name);
        extension item{extension_kind::attribute, std::move(name.ns), std::move(name.local), {}, {}, attr.value(), places[position], anchor};
        if(!already_on_material(item))
            m_found.push_back({element.offset_debug(), std::move(item)});
    }
}

// Several visuals may define one material inline, and the model keeps the first definition; an element holds an
// attribute once, so the material keeps the first value too.
bool extension_collector::already_on_material(const extension &item)
{
    if(item.anchor.owner != extension_owner::material)
        return false;
    const auto [first, added] = m_on_materials.emplace(std::array{item.anchor.name, item.anchor.path, item.ns, item.local}, item.text);
    if(!added && first->second != item.text)
        m_input.log.log(level::warn, diagnostic_code::foreign_element_dropped, item.loc,
                        "dropping attribute '" + item.local + "' in '" + item.ns + "' of material '" + item.anchor.name +
                                "': an earlier definition of the material gives it another value");
    return !added;
}

// An inline material the reader refused is walked under no owner: its content went with it.
void extension_collector::collect_visual(pugi::xml_node node, const visual<double> &built, const std::string &link_name, std::uint32_t index)
{
    const pugi::xml_node written = node.child("material");
    const bool lifted            = built.material_inline && !built.material_inline->name.empty();
    const bool refused           = !built.material_inline && (written.child("color") || written.child("texture"));
    walk(node, {extension_owner::visual, link_name, index, {}}, lifted || refused ? written : pugi::xml_node());
    if(lifted)
        collect(written, extension_owner::material, built.material_inline->name, 0);
}

}
