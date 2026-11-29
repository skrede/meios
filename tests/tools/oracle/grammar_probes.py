# The grammar record's document probes: constructs of xacro's own grammar measured against the
# pinned reference, each recorded as a divergence until the two sides agree.

GRAMMAR_DOCUMENT_PROBES = ("include_find_answering_root_only",
                           "include_find_missing_element_before_parent",
                           "include_held_find_in_property",
                           "include_held_find_in_argument",
                           "include_held_find_directory",
                           "include_find_composed_reads_neighbor",
                           "include_find_trailing_separator",
                           "property_infinity_spelling",
                           "property_overflowing_real",
                           "conditional_real_one",
                           "comment_kept_in_output",
                           "attribute_under_conditional",
                           "attribute_under_macro_body",
                           "attribute_under_included_root",
                           "attribute_under_block_wrapper",
                           "comment_evaluated_under_eval_comments",
                           "comment_before_xacro_element_removed",
                           "processing_instruction_kept",
                           "include_glob_matching_nothing",
                           "include_namespace_not_text",
                           "comment_evaluation_switched_off",
                           "find_without_package_index",
                           "property_chain_deeper_than_depth_ceiling",
                           "include_namespace_read_as_value",
                           "sum_not_a_reference_global",
                           "include_namespace_reads_global_constant",
                           "include_optional_from_expression",
                           "include_optional_nested_missing",
                           "attribute_value_not_text",
                           "integer_intermediate_past_digit_ceiling",
                           "conditional_padded_expression",
                           "element_name_boolean",
                           "number_literal_imaginary")

# Each root is joined under the directory the probe is staged in, in the listed order, and @STAGE@
# in an argument value is that directory resolved.
GRAMMAR_PROBE_ARGUMENTS = {"cwd_command": {"here": "@STAGE@"}}
GRAMMAR_PROBE_ROOTS = {"include_find_answering_root_only": ("include_find_answering_root_only.d/r1",
                                                            "include_find_answering_root_only.d/r2"),
                       **{one: (one + ".d",) for one in ("include_find_missing_element_before_parent",
                                                         "include_held_find_in_property",
                                                         "include_held_find_in_argument",
                                                         "include_held_find_directory",
                                                         "include_find_composed_reads_neighbor",
                                                         "include_find_trailing_separator",
                                                         "find_package_name_with_separator")}}
