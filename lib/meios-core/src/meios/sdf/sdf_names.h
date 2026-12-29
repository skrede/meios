#ifndef HPP_GUARD_MEIOS_SDF_SDF_NAMES_H
#define HPP_GUARD_MEIOS_SDF_SDF_NAMES_H

#include "sdf_detail.h"

#include <pugixml.hpp>

#include <map>
#include <string_view>

namespace meios::detail
{

// Judges the names of a model, its links, joints and frames, and the visuals, collisions and sensors in links and joints, taken in
// document order. The names stay in the document, which has to outlive this.
class sdf_names
{
public:
    // False when the element has to have a name of its own that the format does not reserve, or a sensor its type, and does
    // not. Any other element passes.
    bool admit(pugi::xml_node element, const sdf_input &in);

private:
    // For each kind, the names in use and the kind each was given to. Joints and frames share the set of the links.
    std::map<std::string_view, std::map<std::string_view, std::string_view>> m_taken;

    void take(pugi::xml_node element, const sdf_input &in, bool &ok);
};

}

#endif
