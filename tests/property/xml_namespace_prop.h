#ifndef HPP_GUARD_MEIOS_TESTS_XML_NAMESPACE_PROP_H
#define HPP_GUARD_MEIOS_TESTS_XML_NAMESPACE_PROP_H

#include <meios/records/extension.h>

#include <rapidcheck.h>

#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>

namespace foreign_names
{

// Two differ in case only, one extends another, and one needs escaping.
inline const std::vector<std::string> uris{"urn:a", "urn:A", "urn:a:b", "http://example.com/ns#x", "urn:q?a=1&b=2"};

// A start tag claims at most six prefixes and carries at most two stray declarations, so eight always suffice.
inline constexpr std::size_t prefix_count = 8;

// What one URDF element holds, by expanded name: nothing here says how a name is written.
struct host
{
    std::vector<meios::extension_attribute> attributes;
    std::vector<meios::extension_node> elements;
};

struct content
{
    host link;
    std::vector<host> visuals;
};

// How content is written. Every free choice takes the next number, and zero once they run out: with no choices each
// namespace is declared on the robot alone.
struct spelling
{
    std::vector<std::string> prefixes;
    std::vector<std::uint32_t> choices;
};

rc::Gen<content> any_content();

// Content in which one element carries one expanded attribute name twice.
rc::Gen<content> any_repeating_content();

spelling numbered_prefixes();

rc::Gen<spelling> any_prefixes();

rc::Gen<spelling> any_spelling();

// One attribute name occurring twice on an element is written with two prefixes.
std::string render(const content &what, const spelling &how);

std::vector<meios::extension> expected(const content &what);

// Each extension in James Clark's notation, {uri}local, with its anchor and without locations.
std::vector<std::string> clark_notation(const std::vector<meios::extension> &extensions);

}

#endif
