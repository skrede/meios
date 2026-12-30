#ifndef HPP_GUARD_MEIOS_CORE_BUNDLE_WRITER_DETAIL_H
#define HPP_GUARD_MEIOS_CORE_BUNDLE_WRITER_DETAIL_H

#include "meios/bundle/urdf_writer.h"

#include "meios/records/link.h"
#include "meios/records/joint.h"
#include "meios/records/material.h"
#include "meios/records/geometry.h"

#include "meios/math/vector3.h"
#include "meios/math/transform.h"
#include "meios/math/rotations.h"

#include "meios/diagnostic/diagnostic_code.h"

#include <pugixml.hpp>

#include <map>
#include <string>
#include <vector>
#include <cstddef>
#include <ostream>
#include <optional>
#include <functional>
#include <string_view>

namespace meios::detail
{

bool xml10_char_ok(std::string_view text);

void set_record_text(pugi::xml_attribute attribute, std::string_view text);

void set_record_text(pugi::xml_node text_node, std::string_view text);

// The attribute is empty where the element's own text is meant.
struct text_holder
{
    pugi::xml_node element;
    pugi::xml_attribute attribute;
};

// The first attribute or text of the document, in its order, that the predicate holds for.
std::optional<text_holder> first_holder(pugi::xml_node root, const std::function<bool(std::string_view)> &holds);

std::optional<std::string> unencodable_holder(pugi::xml_node root);

// What is at fault where the document holds a path below an unpacked tree.
std::optional<std::string> scratch_holder(pugi::xml_node root);

// What is at fault where a relative reference was answered by a file out of an unpacked archive: only in the archive does
// it lie beside its document.
std::optional<std::string> stranded_reference(const std::vector<reference_record> &refs);

void save_document(const pugi::xml_document &doc, std::ostream &out);

std::string xyz_string(const vector3<double> &v);

std::string rpy_string(const rpy<double> &r);

void append_origin(pugi::xml_node parent, const transform<double> &tf);

void append_material(pugi::xml_node parent, const material<double> &mat,
                     std::vector<reference_record> &refs);

void append_material_ref(pugi::xml_node parent, const std::string &name);

void append_geometry(pugi::xml_node parent, const geometry<double> &geom,
                     std::vector<reference_record> &refs);

void rewrite_references(pugi::xml_node node, const std::map<std::string, std::string> &remap);

void append_link(pugi::xml_node parent, const link<double> &node,
                 std::vector<reference_record> &refs);

// How many collisions of the link have a friction, which URDF has no element for.
std::size_t frictions_of(const link<double> &node);

struct joint_refusal
{
    diagnostic_code code;
    std::string reason;
};

std::optional<joint_refusal> joint_fault(const joint<double> &edge);

// The joint has passed joint_fault.
void append_joint(pugi::xml_node parent, const joint<double> &edge);

}

#endif
