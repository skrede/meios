#ifndef HPP_GUARD_MEIOS_SDF_CLASSIFY_H
#define HPP_GUARD_MEIOS_SDF_CLASSIFY_H

#include "sdf_table.h"
#include "sdf_detail.h"

#include "meios/detail/scope_cursor.h"

#include <pugixml.hpp>

#include <vector>
#include <optional>
#include <string_view>

namespace meios::detail
{

enum class sdf_class
{
    read,
    sensor,
    unread,
    plugin,
    refused,
    unknown,
    foreign,
    xacro,
    unbound,
    malformed
};

// An attribute the reader passes over while it writes its default counts as read, since nothing it says is lost.
enum class sdf_attribute_class
{
    read,
    unread,
    declaration,
    unknown,
    foreign,
    xacro,
    unbound,
    malformed
};

// The one decision the warnings, the records and the delivery follow, so content is never lost between them.
// In a delivered tree, which is handed over as written, no name or value is refused, and a name without a prefix is
// unknown only if the capture keeps it: a default namespace of its own or its spelling may make the capture drop it.
sdf_class classify_sdf_child(const sdf_element &parent, pugi::xml_node child, bool delivered, scope_cursor &scopes);

sdf_attribute_class classify_sdf_attribute(const sdf_element &row, pugi::xml_node element, pugi::xml_attribute attr, bool delivered, scope_cursor &scopes);

// What becomes of an element of the row for the shape it holds. One of a row without a <geometry> is kept.
enum class sdf_shape
{
    keep,
    leave_out,
    refuse
};

// Never takes the first of two shapes, nor a shape or a part of a mesh for something else, and reports either.
sdf_shape judge_sdf_shape(pugi::xml_node owner, const sdf_element &row, const sdf_input &in);

// Pairs of names are enough here, unlike in the table: the reader reaches an element only through elements it reads.
bool sdf_reads(std::string_view parent, std::string_view child);

bool sdf_reads_attribute(std::string_view element, std::string_view attribute);

// Whether the type of the joint gives its <axis> a meaning. One the format does not have does too, and refuses later.
bool sdf_uses_axis(pugi::xml_node joint);

// Every number of the text, or nothing when one cannot be read. Infinity can, since the specification writes it as a
// default.
std::optional<std::vector<double>> sdf_numbers(std::string_view text);

// Blank text writes no value, and so counts as the default.
bool writes_sdf_default(sdf_kind kind, std::string_view fallback, std::string_view written);

// Whether an element, with everything inside it, says nothing the specification does not already say.
bool writes_only_sdf_defaults(pugi::xml_node element, const sdf_child &place);

// Whether the element would make the model another robot than the document describes, were it passed over.
bool sdf_refuses(std::string_view parent, pugi::xml_node child);

// Blank text writes no value and counts as false. A misspelled value does not.
bool sdf_reads_as_false(std::string_view text);

// Blank text is one too.
bool is_sdf_truth_value(std::string_view text);

// Only for an element sdf_refuses is true of.
void refuse_sdf_element(pugi::xml_node element, const sdf_input &in, bool &ok);

void refuse_sdf_repeat(pugi::xml_node element, const sdf_input &in, bool &ok);

void check_sdf_refused_attributes(pugi::xml_node element, const sdf_input &in, bool &ok);

}

#endif
