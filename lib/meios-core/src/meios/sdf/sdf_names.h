#ifndef HPP_GUARD_MEIOS_SDF_SDF_NAMES_H
#define HPP_GUARD_MEIOS_SDF_SDF_NAMES_H

#include "sdf_detail.h"

#include <pugixml.hpp>

#include <map>
#include <set>
#include <string_view>

namespace meios::detail
{

// Judges the names of a model, its links and their visuals, collisions and sensors, taken in document order. The names
// stay in the document, which has to outlive this.
class sdf_names
{
public:
    // False when the element has to have a name of its own that the format does not reserve, or a sensor its type, and does
    // not. Any other element passes.
    bool admit(pugi::xml_node element, const sdf_input &in);

private:
    std::map<std::string_view, std::set<std::string_view>> m_taken;

    void take(pugi::xml_node element, const sdf_input &in, bool &ok);
};

}

#endif
