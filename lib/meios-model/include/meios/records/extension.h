#ifndef HPP_GUARD_MEIOS_MODEL_RECORDS_EXTENSION_H
#define HPP_GUARD_MEIOS_MODEL_RECORDS_EXTENSION_H

#include "meios/diagnostic/source_location.h"

#include <string>
#include <vector>
#include <cstdint>

namespace meios
{

enum class extension_owner
{
    robot,
    material,
    link,
    joint,
    visual,
    collision,
    inertial,
    frame
};

enum class extension_kind
{
    element,
    attribute
};

struct extension_attribute
{
    std::string ns;
    std::string local;
    std::string value;
    source_location loc;
};

struct extension_node
{
    std::string ns;
    std::string local;
    std::vector<extension_attribute> attributes;
    std::vector<extension_node> children;
    std::string text;
    source_location loc;
};

// The path is the element path below the owner; the index places the content among a link's visuals or collisions,
// which URDF leaves unnamed.
struct extension_anchor
{
    extension_owner owner;
    std::string name;
    std::uint32_t index;
    std::string path;
};

// For kind attribute, ns, local and text hold the foreign attribute and the anchor's path names the element carrying it.
struct extension
{
    extension_kind kind;
    std::string ns;
    std::string local;
    std::vector<extension_attribute> attributes;
    std::vector<extension_node> children;
    std::string text;
    source_location loc;
    extension_anchor anchor;
};

}

#endif
