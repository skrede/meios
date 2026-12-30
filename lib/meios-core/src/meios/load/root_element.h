#ifndef HPP_GUARD_MEIOS_LOAD_ROOT_ELEMENT_H
#define HPP_GUARD_MEIOS_LOAD_ROOT_ELEMENT_H

#include <string>
#include <string_view>

// Declared and not included: the command line reads this header without pugixml.
namespace pugi
{
class xml_node;
}

namespace meios::detail
{

pugi::xml_node first_element(const pugi::xml_node &document);

// The name as written, with its prefix; empty for a text that does not parse.
std::string root_element_of(std::string_view bytes);

}

#endif
