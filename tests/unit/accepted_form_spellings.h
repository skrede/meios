#ifndef HPP_GUARD_MEIOS_UNIT_ACCEPTED_FORM_SPELLINGS_H
#define HPP_GUARD_MEIOS_UNIT_ACCEPTED_FORM_SPELLINGS_H

#include "accepted_forms.h"

#include <cstddef>
#include <iterator>
#include <optional>
#include <string_view>

namespace accepted
{

struct form_spelling
{
    form named;
    std::string_view name;
};

// Closed at these spellings with no default arm, the way the construct vocabulary is closed: a
// spelling outside the table resolves to nothing rather than reaching a member by accident.
inline constexpr form_spelling form_spellings[] = {
    { form::integer_literal, "integer-literal" },
    { form::real_literal, "real-literal" },
    { form::nonfinite_real, "nonfinite-real" },
    { form::nonfinite_math, "nonfinite-math" },
    { form::string_literal, "string-literal" },
    { form::string_literal_double_quoted, "string-literal-double-quoted" },
    { form::true_literal, "true-literal" },
    { form::false_literal, "false-literal" },
    { form::expression_comment, "expression-comment" },
    { form::parenthesized_group, "parenthesized-group" },
    { form::name_reference, "name-reference" },
    { form::pi_constant, "pi-constant" },
    { form::unary_minus, "unary-minus" },
    { form::unary_plus, "unary-plus" },
    { form::logical_not, "logical-not" },
    { form::addition, "addition" },
    { form::subtraction, "subtraction" },
    { form::multiplication, "multiplication" },
    { form::true_division, "true-division" },
    { form::floor_division, "floor-division" },
    { form::modulo, "modulo" },
    { form::power, "power" },
    { form::less_than, "less-than" },
    { form::less_or_equal, "less-or-equal" },
    { form::greater_than, "greater-than" },
    { form::greater_or_equal, "greater-or-equal" },
    { form::numeric_equality, "numeric-equality" },
    { form::numeric_inequality, "numeric-inequality" },
    { form::chained_comparison, "chained-comparison" },
    { form::string_equality, "string-equality" },
    { form::logical_and, "logical-and" },
    { form::logical_or, "logical-or" },
    { form::conditional, "conditional" },
    { form::mapping_membership, "mapping-membership" },
    { form::string_membership, "string-membership" },
    { form::mapping_subscript, "mapping-subscript" },
    { form::sequence_subscript, "sequence-subscript" },
    { form::negative_index, "negative-index" },
    { form::dotted_member, "dotted-member" },
    { form::string_concatenation, "string-concatenation" },
    { form::string_truth, "string-truth" },
    { form::named_split, "named-split" },
    { form::mapping_literal, "mapping-literal" },
    { form::auxiliary_document_load, "auxiliary-document-load" },
    { form::absolute_value, "absolute-value" },
    { form::arc_cosine, "arc-cosine" },
    { form::arc_sine, "arc-sine" },
    { form::arc_tangent, "arc-tangent" },
    { form::arc_tangent_of_two, "arc-tangent-of-two" },
    { form::ceiling, "ceiling" },
    { form::cosine, "cosine" },
    { form::to_degrees, "to-degrees" },
    { form::floor, "floor" },
    { form::maximum, "maximum" },
    { form::minimum, "minimum" },
    { form::to_radians, "to-radians" },
    { form::sine, "sine" },
    { form::square_root, "square-root" },
    { form::tangent, "tangent" },
    { form::radians_tag, "radians-tag" },
    { form::degrees_tag, "degrees-tag" },
    { form::meters_tag, "meters-tag" },
    { form::millimeters_tag, "millimeters-tag" },
    { form::foot_tag, "foot-tag" },
    { form::inches_tag, "inches-tag" },
    { form::document_sequence, "document-sequence" },
    { form::alias, "alias" },
    { form::merge_key, "merge-key" },
    { form::duplicate_key, "duplicate-key" },
    { form::non_string_key, "non-string-key" },
    { form::global_constant, "global-constant" },
    { form::math_head, "math-head" },
    { form::python_head, "python-head" },
    { form::none_literal, "none-literal" },
    { form::not_in, "not-in" },
    { form::is_none, "is-none" },
    { form::xacro_helper, "xacro-helper" },
    { form::string_repetition, "string-repetition" },
    { form::string_ordering, "string-ordering" },
    { form::split_count, "split-count" },
    { form::format_operator, "format-operator" },
    { form::format_argument_list, "format-argument-list" },
    { form::format_mapping, "format-mapping" },
    { form::unit_tag_expression, "unit-tag-expression" },
    { form::list_literal, "list-literal" },
    { form::sequence_membership, "sequence-membership" },
    { form::container_equality, "container-equality" },
    { form::sequence_slice, "sequence-slice" },
    { form::sequence_concatenation, "sequence-concatenation" },
    { form::sequence_repetition, "sequence-repetition" },
    { form::python_builtin_call, "python-builtin-call" },
    { form::string_lowering, "string-lowering" },
    { form::string_replacement, "string-replacement" },
    { form::keys_view, "keys-view" },
    { form::list_comprehension, "list-comprehension" },
    { form::integer_shift, "integer-shift" },
    { form::bitwise_operation, "bitwise-operation" }
};

inline constexpr std::size_t form_count = std::size(form_spellings);

// Each row sits at the index of the member it names, which makes the pairing total.
constexpr bool form_spellings_are_paired()
{
    for(std::size_t at = 0; at < form_count; ++at)
        if(form_spellings[at].named != static_cast<form>(at))
            return false;
    return true;
}

static_assert(form_spellings_are_paired(), "each spelling sits at the index of the form it names");
static_assert(static_cast<std::size_t>(form::bitwise_operation) + 1 == form_count,
              "every accepted form carries a spelling");

inline std::string_view form_name(form one)
{
    return form_spellings[static_cast<std::size_t>(one)].name;
}

inline std::optional<form> form_from_name(std::string_view spelling)
{
    for(const form_spelling &one : form_spellings)
    {
        if(one.name == spelling)
            return one.named;
    }
    return std::nullopt;
}

}

#endif
