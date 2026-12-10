#ifndef HPP_GUARD_MEIOS_UNIT_ACCEPTED_FORMS_H
#define HPP_GUARD_MEIOS_UNIT_ACCEPTED_FORMS_H

#include <cstdint>

namespace accepted
{

// Read off the evaluator's dispatch sites; a member is a spelling or a shape the evaluator decides on, never
// a coercion between kinds.
enum class form : std::uint32_t
{
    integer_literal,
    real_literal,
    nonfinite_real,
    nonfinite_math,
    string_literal,
    string_literal_double_quoted,
    true_literal,
    false_literal,
    expression_comment,
    parenthesized_group,
    name_reference,
    pi_constant,
    unary_minus,
    unary_plus,
    logical_not,
    addition,
    subtraction,
    multiplication,
    true_division,
    floor_division,
    modulo,
    power,
    less_than,
    less_or_equal,
    greater_than,
    greater_or_equal,
    numeric_equality,
    numeric_inequality,
    chained_comparison,
    string_equality,
    logical_and,
    logical_or,
    conditional,
    mapping_membership,
    string_membership,
    mapping_subscript,
    sequence_subscript,
    negative_index,
    dotted_member,
    string_concatenation,
    string_truth,
    named_split,
    mapping_literal,
    auxiliary_document_load,
    absolute_value,
    arc_cosine,
    arc_sine,
    arc_tangent,
    arc_tangent_of_two,
    ceiling,
    cosine,
    to_degrees,
    floor,
    maximum,
    minimum,
    to_radians,
    sine,
    square_root,
    tangent,
    radians_tag,
    degrees_tag,
    meters_tag,
    millimeters_tag,
    foot_tag,
    inches_tag,
    document_sequence,
    alias,
    merge_key,
    duplicate_key,
    non_string_key,
};

}

#endif
