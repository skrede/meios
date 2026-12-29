#ifndef HPP_GUARD_MEIOS_SDF_WALK_H
#define HPP_GUARD_MEIOS_SDF_WALK_H

#include "classify.h"
#include "sdf_detail.h"

#include "meios/urdf/urdf_detail.h"

#include "meios/records/extension.h"

#include "meios/diagnostic/diagnostic_code.h"

#include <pugixml.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <string_view>

namespace meios::detail
{

// Content to deliver as an extension: the attribute with its position in the tag, or the element itself where the
// attribute is empty.
struct sdf_found
{
    pugi::xml_node element;
    pugi::xml_attribute attribute;
    std::size_t position;
    extension_anchor anchor;
};

struct sdf_link_nodes
{
    pugi::xml_node link;
    kept_elements kept;
};

struct sdf_walked
{
    pugi::xml_node model;
    std::vector<sdf_link_nodes> links;
    std::vector<pugi::xml_node> joints;
    std::vector<pugi::xml_node> frames;
    std::vector<sdf_found> found;
    // False once anything was refused.
    bool ok;
};

// Classifies each element once, in document order, and reports what its class calls for. Only elements the table lists are
// entered, so the depth is that of the table, whatever the depth of the document.
sdf_walked walk_sdf(pugi::xml_node root, const sdf_input &in);

// Notes an element that becomes a record, and gives the anchor of what it holds.
extension_anchor keep_sdf_element(pugi::xml_node element, const extension_anchor &above, sdf_walked &walked);

// False when the plugin refuses the document. Otherwise it was removed from the tree, and its handle is dead.
bool settle_sdf_plugin(pugi::xml_node plugin, const sdf_input &in);

// Empties each default namespace with a warning and reports each illegal declaration. In a delivered tree the capture
// reports the prefixed ones, but it never sees the default one.
void ignore_sdf_declarations(pugi::xml_node element, bool delivered, const sdf_input &in);

// An attribute to report, with its position in the tag.
struct sdf_noted
{
    pugi::xml_attribute attribute;
    std::size_t position;
    sdf_attribute_class kind;
};

// Written as `<link name='base'>`.
std::string sdf_named(pugi::xml_node element);

// Written as `<visual name='shell'> under <link>`: a parent's name would be written out again for each of its children.
std::string sdf_placed(pugi::xml_node element);

// Reports at the value of the attribute.
void refuse_sdf_attribute(pugi::xml_node element, pugi::xml_attribute attr, diagnostic_code code, std::string_view reason, const sdf_input &in, bool &ok);

void warn_sdf_dropped(pugi::xml_node element, sdf_class kind, const sdf_input &in);

// These say that the content is delivered only where the tree it stands in surely arrives.
void warn_sdf_kept(pugi::xml_node element, bool arrives, const sdf_input &in);

void warn_sdf_unread(pugi::xml_node element, bool arrives, const sdf_input &in);

void warn_sdf_kept_attributes(pugi::xml_node element, const std::vector<sdf_noted> &noted, bool arrives, const sdf_input &in);

// For an element the reader reads. An unread attribute of it always arrives.
void warn_sdf_attributes(pugi::xml_node element, const std::vector<sdf_noted> &noted, const sdf_input &in);

}

#endif
