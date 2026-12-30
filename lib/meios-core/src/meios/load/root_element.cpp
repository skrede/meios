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
    if(!probe.load_buffer(bytes.data(), bytes.size()))
        return {};
    return first_element(probe).name();
}

}
