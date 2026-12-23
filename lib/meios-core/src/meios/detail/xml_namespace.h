#ifndef HPP_GUARD_MEIOS_DETAIL_XML_NAMESPACE_H
#define HPP_GUARD_MEIOS_DETAIL_XML_NAMESPACE_H

#include <pugixml.hpp>

#include <map>
#include <string>
#include <vector>
#include <cstddef>
#include <functional>
#include <string_view>

namespace meios::detail
{

inline constexpr std::string_view xml_namespace_uri   = "http://www.w3.org/XML/1998/namespace";
inline constexpr std::string_view xmlns_namespace_uri = "http://www.w3.org/2000/xmlns/";

struct expanded_name
{
    std::string ns;
    std::string local;
};

enum class name_fault
{
    none,
    unbound,
    malformed
};

enum class declaration_fault
{
    none,
    undeclared_prefix,
    xml_rebound,
    xml_uri_taken,
    xmlns_declared,
    xmlns_uri_bound,
    malformed
};

struct declaration_report
{
    pugi::xml_attribute declaration;
    declaration_fault fault;
};

bool is_ncname(std::string_view part);

bool is_declaration(std::string_view attribute);

declaration_fault classify_declaration(std::string_view attribute, std::string_view uri);

std::string_view declaration_rule(declaration_fault fault);

// Namespaces in XML 1.0, sections 3, 5 and 6: https://www.w3.org/TR/xml-names/
// An illegal declaration still binds its prefix, as invalid, so names using it resolve as unbound rather than to an
// outer binding the author meant to replace.
class namespace_scope
{
    struct binding
    {
        std::string prefix;
        std::string uri;
        bool valid;
    };

public:
    std::size_t enter(pugi::xml_node element, bool defaults_apply, std::vector<declaration_report> &faults);

    void leave(std::size_t mark);

    name_fault element_name(std::string_view qname, expanded_name &out) const;

    name_fault attribute_name(std::string_view qname, expanded_name &out) const;

private:
    std::vector<binding> m_bindings;
    // The positions in m_bindings of each prefix's declarations in force, innermost last. Ordered, since a document picks
    // the prefixes and could aim them at one bucket of a hash table.
    std::map<std::string, std::vector<std::size_t>, std::less<>> m_innermost;

    name_fault resolve(std::string_view prefix, std::string &uri) const;
};

// Enters every ancestor of element from the document root down; a default declaration counts only on an ancestor at
// or below captured_root.
namespace_scope scope_above(pugi::xml_node element, pugi::xml_node captured_root);

}

#endif
