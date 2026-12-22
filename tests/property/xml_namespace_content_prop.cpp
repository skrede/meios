#include "xml_namespace_prop.h"

#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <iomanip>
#include <ostream>
#include <sstream>
#include <functional>

namespace foreign_names
{

namespace
{

// Several are names URDF or xacro gives a meaning to when no namespace is involved.
const std::vector<std::string> locals{"k", "K", "name", "link", "robot", "value", "gazebo", "geometry", "a-b.c"};

const std::vector<std::string> texts{"", "x", "1 < 2 & 3", "two  \"words\""};

const std::vector<std::string> blocks{"gazebo", "ros2_control", "transmission", "sensor"};

std::vector<std::string> uris_or_none()
{
    std::vector<std::string> out = uris;
    out.push_back("");
    return out;
}

std::vector<meios::extension_attribute> some_attributes(const std::vector<std::string> &namespaces)
{
    const auto one = rc::gen::exec([namespaces] { return meios::extension_attribute{*rc::gen::elementOf(namespaces), *rc::gen::elementOf(locals), *rc::gen::elementOf(texts), {}}; });
    const auto expanded = [](const meios::extension_attribute &of) { return of.ns + ' ' + of.local; };
    return *rc::gen::uniqueBy<std::vector<meios::extension_attribute>>(*rc::gen::inRange<std::size_t>(0, 4), one, expanded);
}

meios::extension_node some_element(std::int32_t levels_below)
{
    meios::extension_node out{*rc::gen::elementOf(uris_or_none()), *rc::gen::elementOf(locals), some_attributes(uris_or_none()), {}, *rc::gen::elementOf(texts), {}};
    for(std::int32_t left = levels_below == 0 ? 0 : *rc::gen::inRange<std::int32_t>(0, 4); left > 0; --left)
        out.children.push_back(some_element(levels_below - 1));
    return out;
}

host some_host()
{
    host out{some_attributes(uris), {}};
    for(std::int32_t left = *rc::gen::inRange<std::int32_t>(0, 4); left > 0; --left)
    {
        out.elements.push_back(some_element(2));
        if(out.elements.back().ns.empty())
            out.elements.back().local = *rc::gen::elementOf(blocks);
    }
    return out;
}

content some_content()
{
    content out{some_host(), {}};
    for(std::int32_t left = *rc::gen::inRange<std::int32_t>(0, 4); left > 0; --left)
        out.visuals.push_back(some_host());
    return out;
}

using attribute_list = std::reference_wrapper<std::vector<meios::extension_attribute>>;

void list_attributes(std::vector<meios::extension_attribute> &attributes, std::vector<meios::extension_node> &elements, std::vector<attribute_list> &out)
{
    out.push_back(attributes);
    for(meios::extension_node &one : elements)
        list_attributes(one.attributes, one.children, out);
}

content some_repeating_content()
{
    content out = some_content();
    std::vector<attribute_list> lists;
    list_attributes(out.link.attributes, out.link.elements, lists);
    for(host &one : out.visuals)
        list_attributes(one.attributes, one.elements, lists);
    std::vector<meios::extension_attribute> &chosen = lists[*rc::gen::inRange<std::size_t>(0, lists.size())];

    const std::string uri   = *rc::gen::elementOf(uris);
    const std::string local = *rc::gen::elementOf(locals);
    std::erase_if(chosen, [&](const meios::extension_attribute &one) { return one.ns == uri && one.local == local; });
    chosen.insert(chosen.begin(), {uri, local, *rc::gen::elementOf(texts), {}});
    chosen.push_back({uri, local, *rc::gen::elementOf(texts), {}});
    return out;
}

// The letters make near misses of the three reserved prefixes likely.
std::vector<std::string> some_prefixes()
{
    const auto one = rc::gen::exec(
            []
            {
                const std::string head = *rc::gen::elementOf(std::vector<std::string>{"a", "b", "A", "X", "_", "xm", "xml", "xmln", "xacr"});
                return head + *rc::gen::container<std::string>(rc::gen::elementOf(std::string("aosxAlnr0-._")));
            });
    const auto allowed = rc::gen::suchThat(one, [](const std::string &of) { return of != "xacro" && of != "xml" && of != "xmlns"; });
    return *rc::gen::unique<std::vector<std::string>>(prefix_count, allowed);
}

void expect(const host &from, const meios::extension_anchor &anchor, std::vector<meios::extension> &out)
{
    for(const meios::extension_attribute &one : from.attributes)
        out.push_back({meios::extension_kind::attribute, one.ns, one.local, {}, {}, one.value, {}, anchor});
    for(const meios::extension_node &one : from.elements)
        out.push_back({meios::extension_kind::element, one.ns, one.local, one.attributes, one.children, one.text, {}, anchor});
}

template<typename Node>
void write(std::ostream &out, const Node &node)
{
    out << '{' << node.ns << '}' << node.local << '[';
    for(const meios::extension_attribute &one : node.attributes)
        out << " {" << one.ns << '}' << one.local << '=' << std::quoted(one.value);
    out << " ] " << std::quoted(node.text) << " (";
    for(const meios::extension_node &child : node.children)
        write(out, child);
    out << ')';
}

}

rc::Gen<content> any_content()
{
    return rc::gen::exec(some_content);
}

rc::Gen<content> any_repeating_content()
{
    return rc::gen::exec(some_repeating_content);
}

spelling numbered_prefixes()
{
    spelling out;
    for(std::size_t at = 0; at < prefix_count; ++at)
        out.prefixes.push_back('a' + std::to_string(at));
    return out;
}

rc::Gen<spelling> any_prefixes()
{
    return rc::gen::exec([] { return spelling{some_prefixes(), {}}; });
}

rc::Gen<spelling> any_spelling()
{
    return rc::gen::exec(
            []
            {
                const auto choice = rc::gen::resize(rc::kNominalSize, rc::gen::inRange<std::uint32_t>(0, 840));
                return spelling{some_prefixes(), *rc::gen::container<std::vector<std::uint32_t>>(300, choice)};
            });
}

std::vector<meios::extension> expected(const content &what)
{
    std::vector<meios::extension> out;
    expect(what.link, {meios::extension_owner::link, "l", 0, ""}, out);
    for(std::uint32_t at = 0; at < what.visuals.size(); ++at)
        expect(what.visuals[at], {meios::extension_owner::visual, "l", at, ""}, out);
    return out;
}

std::vector<std::string> clark_notation(const std::vector<meios::extension> &extensions)
{
    std::vector<std::string> out;
    for(const meios::extension &one : extensions)
    {
        std::ostringstream text;
        text << (one.kind == meios::extension_kind::element ? "element " : "attribute ");
        write(text, one);
        text << " @ " << static_cast<int>(one.anchor.owner) << ' ' << std::quoted(one.anchor.name) << ' ' << one.anchor.index << ' ' << std::quoted(one.anchor.path);
        out.push_back(text.str());
    }
    return out;
}

}
