#ifndef HPP_GUARD_MEIOS_UNIT_GRAMMAR_CONSTRUCT_LEXICAL_H
#define HPP_GUARD_MEIOS_UNIT_GRAMMAR_CONSTRUCT_LEXICAL_H

#include "grammar_constructs.h"

namespace grammar
{

inline constexpr pairing lexical_pairings[] = {
        {"token.dollar_dollar_brace", carrier::agreement, "dollar_run_escapes_openers include_escaped_find", standing::agrees},
        {"token.expr", carrier::corpus, "ur_type=ur5e", standing::agrees},
        {"token.expr", carrier::expression, "e01 e02 n06", standing::agrees},
        {"token.expr", carrier::agreement,
         "property_exact_span_open_span_unread expression_reads_normalized_name expression_normalized_keyword_is_a_name expression_invalid_character expression_unicode_space_at_edge "
         "conditional_quoted_text",
         standing::agrees},
        {"token.expr", carrier::agreement, "xacro_attribute_never_evaluated", standing::agrees},
        {"token.expr", carrier::agreement, "integer_literal_wide", standing::agrees},
        {"token.expr", carrier::agreement, "wide_integer_compared wide_integer_compared_with_real", standing::agrees},
        {"token.expr", carrier::agreement, "wide_integer_negated wide_integer_added wide_integer_doubled", standing::agrees},
        {"token.expr", carrier::agreement, "wide_integer_read_by_name_added integer_power_beyond_64_bits wide_integer_squared", standing::agrees},
        {"token.expr", carrier::agreement, "wide_integer_floor_division wide_integer_modulo wide_integer_halved wide_integer_divided", standing::agrees},
        {"token.expr", carrier::agreement, "wide_integer_beside_real wide_integer_real_power real_floored_beyond_64_bits", standing::agrees},
        {"token.expr", carrier::agreement, "real_floor_division", standing::agrees},
        {"token.expr", carrier::agreement, "real_remainder_zero_sign integer_literal_leading_zero", standing::agrees},
        {"token.expr", carrier::agreement,
         "number_literal_forms number_literal_wide_prefixed number_literal_separator_doubled number_literal_separator_leading_zero number_literal_digit_outside_base",
         standing::agrees},
        {"token.expr", carrier::manifest, "sum_not_a_reference_global", standing::refuses_listed},
        {"token.expr", carrier::manifest, "integer_intermediate_past_digit_ceiling", standing::deliberate},
        {"token.expr", carrier::manifest, "number_literal_imaginary", standing::refuses_listed},
        {"token.extension", carrier::corpus, "ur_type=ur5e", standing::agrees},
        {"token.extension", carrier::agreement, "command_nested_in_default include_find_composed", standing::agrees},
        {"token.extension", carrier::manifest, "empty_command include_find_composed_reads_neighbor", standing::refuses_listed},
        {"token.text", carrier::corpus, "ur_type=ur5e", standing::agrees},
        {"token.text", carrier::agreement, "dollar_run_before_text", standing::agrees},

        {"command.arg", carrier::corpus, "ur_type=ur5e", standing::agrees},
        {"command.arg", carrier::agreement, "arg_command_without_name property_default_reads_argument", standing::agrees},
        {"command.arg", carrier::agreement, "caller_argument_as_given", standing::agrees},
        {"command.arg", carrier::manifest, "cwd_command include_held_find_in_argument", standing::refuses_listed},
        {"command.arg", carrier::generated, "include_004", standing::refuses_listed},
        {"command.dirname", carrier::manifest, "dirname_command", standing::open},
        {"command.env", carrier::agreement, "env_variable_unset", standing::agrees},
        {"command.env", carrier::manifest, "env_command_two_words", standing::open},
        {"command.find", carrier::corpus, "ur_type=ur5e", standing::agrees},
        {"command.find", carrier::agreement, "include_find_composed include_find_padded_package", standing::agrees},
        {"command.find", carrier::manifest, "include_find_answering_root_only include_find_missing_element_before_parent include_find_trailing_separator", standing::open},
        {"command.find", carrier::manifest, "include_held_find_in_property include_held_find_directory include_find_composed_reads_neighbor", standing::refuses_listed},
        {"command.find", carrier::generated, "include_024", standing::open},
        {"command.find", carrier::generated, "include_030 include_050 include_071 include_145 include_146", standing::refuses_listed},
        {"command.optenv", carrier::agreement, "optenv_command_without_name", standing::agrees},
        {"command.optenv", carrier::manifest, "optenv_command_fallback_words", standing::open},

        {"form.xmlns_prefix", carrier::agreement, "macro_namespace_lifted", standing::agrees},
        {"form.cwd", carrier::manifest, "cwd_command", standing::refuses_listed},
        {"form.xmlns_prefix_import_xml_namespaces", carrier::agreement, "included_root_namespace_lifted", standing::agrees},
        {"form.macro_call", carrier::corpus, "ur_type=ur5e", standing::agrees},
        {"form.macro_call", carrier::agreement, "macro_call_undeclared_parameter macro_defined_in_macro_used_after_call include_namespace_dotted_macro", standing::agrees},
        {"form.macro_call", carrier::agreement, "namespace_nested_reads", standing::agrees},
        {"form.macro_call", carrier::agreement, "macro_argument_literal_reading macro_argument_wide_integer_forwarded", standing::agrees},
        {"form.macro_call", carrier::agreement, "element_renamed_to_macro_call", standing::agrees},
        {"form.xacro_attribute_prefix", carrier::agreement, "xacro_attribute_removed xacro_attribute_never_evaluated xacro_namespace_declaration_evaluated", standing::agrees},
        {"form.eval_comments", carrier::manifest, "comment_evaluated_under_eval_comments", standing::open},
        {"form.eval_comments_off", carrier::manifest, "comment_evaluation_switched_off", standing::open},
        {"form.target_namespace", carrier::agreement, "root_target_namespace", standing::agrees},
        {"form.eval_prefix", carrier::agreement, "eval_unicode_digits eval_double_underscore", standing::agrees},
        {"form.eval_prefix", carrier::agreement, "eval_argument_separator_character", standing::agrees},
        {"form.eval_prefix", carrier::manifest, "eval_command_padded", standing::open},
        {"form.eval_prefix", carrier::manifest, "eval_command_empty eval_command_blank", standing::refuses_listed},
};

}

#endif
