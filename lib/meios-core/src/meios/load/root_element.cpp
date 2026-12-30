#include "root_element.h"

#include <pugixml.hpp>

#include <string>
#include <string_view>

namespace meios::detail
{

pugi::xml_node first_element(const pugi::xml_node &document)
{
    for(pugi::xml_node child : document.children())
        if(child.type() == pugi::node_element)
            return child;
    return {};
}

std::string root_element_of(std::string_view bytes)
{
    pugi::xml_document probe;
    // A failed parse keeps the elements before the fault, so the root of a torn document is still known.
    probe.load_buffer(bytes.data(), bytes.size());
    return first_element(probe).name();
}

}
