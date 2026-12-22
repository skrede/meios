#include "xml_namespace_prop.h"

#include <map>
#include <set>
#include <string>
#include <vector>
#include <cstddef>
#include <utility>
#include <string_view>

namespace foreign_names
{

namespace
{

using bindings = std::map<std::string, std::string>;

struct start_tag
{
    bindings bound;
    bindings declared;
    std::set<std::string> claimed;

    void declare(const std::string &prefix, const std::string &uri)
    {
        bound[prefix]    = uri;
        declared[prefix] = uri;
    }

    std::vector<std::string> prefixes_of(const std::string &uri) const
    {
        std::vector<std::string> out;
        for(const auto &[prefix, value] : bound)
            if(!prefix.empty() && value == uri)
                out.push_back(prefix);
        return out;
    }
};

std::string escaped(std::string_view raw)
{
    std::string out;
    for(char one : raw)
        out += one == '&' ? "&amp;" : one == '<' ? "&lt;" : one == '"' ? "&quot;" : std::string(1, one);
    return out;
}

std::string assignment(const std::string &name, const std::string &value)
{
    return ' ' + name + "=\"" + escaped(value) + '"';
}

class renderer
{
public:
    explicit renderer(const spelling &how)
            : m_next(0)
            , m_how(how)
    {
    }

    std::string robot(const content &what)
    {
        start_tag root = urdf_tag({{"", ""}}, {});
        for(std::size_t at = 0; at < uris.size(); ++at)
            if(pick(2) == 0)
                root.declare(m_how.prefixes[at], uris[at]);
        const start_tag link = urdf_tag(root.bound, what.link.attributes);
        std::string out      = "<robot name=\"r\"" + attributes(root, {}) + '>';
        out += "<link name=\"l\"" + attributes(link, what.link.attributes) + '>' + elements(what.link, link.bound);
        for(const host &one : what.visuals)
        {
            const start_tag visual = urdf_tag(link.bound, one.attributes);
            out += "<visual" + attributes(visual, one.attributes) + "><geometry><box size=\"1 1 1\"/></geometry>" + elements(one, visual.bound) + "</visual>";
        }
        return out + "</link></robot>";
    }

private:
    std::size_t m_next;
    const spelling &m_how;

    std::size_t pick(std::size_t count)
    {
        return m_next < m_how.choices.size() ? m_how.choices[m_next++] % count : 0;
    }

    const std::string &one_of(const std::vector<std::string> &from)
    {
        return from.at(pick(from.size()));
    }

    // A URDF element takes no default namespace, so the one it declares binds nothing.
    start_tag urdf_tag(const bindings &above, const std::vector<meios::extension_attribute> &attributes)
    {
        start_tag tag{above, {}, {}};
        if(pick(4) == 1)
            tag.declared[""] = one_of(uris);
        bind(tag, "", attributes);
        return tag;
    }

    void choose_default(start_tag &tag, const meios::extension_node &node, bool is_top)
    {
        const std::size_t choice = pick(4);
        if(choice != 0)
            tag.declare("", choice == 1 ? std::string() : choice == 2 ? one_of(uris) : node.ns);
        if(node.ns.empty() && !is_top && !tag.bound[""].empty())
            tag.declare("", "");
    }

    // Claims a prefix bound to the namespace for this tag, declaring one if none is left.
    void claim(start_tag &tag, const std::string &uri)
    {
        std::vector<std::string> usable = tag.prefixes_of(uri);
        std::erase_if(usable, [&](const std::string &one) { return tag.claimed.contains(one); });
        if(usable.empty())
        {
            usable = m_how.prefixes;
            std::erase_if(usable, [&](const std::string &one) { return tag.claimed.contains(one) || tag.declared.contains(one); });
            usable = {one_of(usable)};
            tag.declare(usable.front(), uri);
        }
        tag.claimed.insert(one_of(usable));
    }

    // Stray declarations repeat a binding in scope or hide one; what the tag still lacks is then declared on it.
    void bind(start_tag &tag, const std::string &element_uri, const std::vector<meios::extension_attribute> &attributes)
    {
        for(std::size_t stray = pick(3); stray > 0; --stray)
        {
            const std::string &prefix = one_of(m_how.prefixes);
            tag.declare(prefix, one_of(uris));
        }
        if(!element_uri.empty())
            claim(tag, element_uri);
        std::set<std::string> uris_seen{"", element_uri};
        std::set<std::pair<std::string, std::string>> names_seen;
        for(const meios::extension_attribute &one : attributes)
        {
            const bool repeated = !names_seen.emplace(one.ns, one.local).second;
            if(uris_seen.insert(one.ns).second || repeated)
                claim(tag, one.ns);
        }
    }

    std::string attributes(const start_tag &tag, const std::vector<meios::extension_attribute> &list)
    {
        std::string declarations;
        for(const auto &[prefix, uri] : tag.declared)
            declarations += assignment(prefix.empty() ? "xmlns" : "xmlns:" + prefix, uri);
        std::string written;
        bindings earlier;
        for(const meios::extension_attribute &one : list)
        {
            std::vector<std::string> usable = tag.prefixes_of(one.ns);
            std::string &taken              = earlier[one.ns + ' ' + one.local];
            std::erase(usable, taken);
            taken = one.ns.empty() ? std::string() : one_of(usable);
            written += assignment(taken.empty() ? one.local : taken + ':' + one.local, one.value);
        }
        return pick(2) == 0 ? declarations + written : written + declarations;
    }

    std::string elements(const host &at, const bindings &above)
    {
        std::string out;
        for(const meios::extension_node &one : at.elements)
            out += element(one, above, true);
        return out;
    }

    // An unprefixed child of a URDF element is read as URDF whatever its default namespace, so a top element in a
    // namespace is always written with a prefix.
    std::string element(const meios::extension_node &node, const bindings &above, bool is_top)
    {
        start_tag tag{above, {}, {}};
        choose_default(tag, node, is_top);
        const bool prefixed = !node.ns.empty() && (is_top || tag.bound[""] != node.ns || pick(2) == 0);
        bind(tag, prefixed ? node.ns : "", node.attributes);
        const std::string name = prefixed ? one_of(tag.prefixes_of(node.ns)) + ':' + node.local : node.local;
        std::string out        = '<' + name + attributes(tag, node.attributes) + '>' + escaped(node.text);
        for(const meios::extension_node &child : node.children)
            out += element(child, tag.bound, false);
        return out + "</" + name + '>';
    }
};

}

std::string render(const content &what, const spelling &how)
{
    return renderer(how).robot(what);
}

}
