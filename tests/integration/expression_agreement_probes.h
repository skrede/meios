#ifndef HPP_GUARD_MEIOS_TESTS_EXPRESSION_AGREEMENT_PROBES_H
#define HPP_GUARD_MEIOS_TESTS_EXPRESSION_AGREEMENT_PROBES_H

#include "agreement_probes.h"

#include <vector>

namespace differential
{

// Spelled exactly as expression_agreement_probes.py spells them, at the same positions.
inline const std::vector<agreement_probe> expression_agreement_probes{
        agreement_probe{"string_literal_double_quoted", "string_literal_double_quoted", {}},
        agreement_probe{"expression_comment", "expression_comment", {}},
        agreement_probe{"property_infinity_spelling", "property_infinity_spelling", {}},
        agreement_probe{"property_overflowing_real", "property_overflowing_real", {}},
        agreement_probe{"include_namespace_reads_global_constant", "include_namespace_reads_global_constant", {}},
        agreement_probe{"include_namespace_reads_math", "include_namespace_reads_math", {}},
        agreement_probe{"eval_command_constants", "eval_command_constants", {}},
        agreement_probe{"property_none_compared", "property_none_compared", {}},
        agreement_probe{"include_namespace_read_as_value", "include_namespace_read_as_value", {}},
        agreement_probe{"include_namespace_truth", "include_namespace_truth", {}},
        agreement_probe{"argument_helper_call", "argument_helper_call", {}},
        agreement_probe{"argument_helper_forms", "argument_helper_forms", {}},
        agreement_probe{"xacro_message_helpers", "xacro_message_helpers", {}},
        agreement_probe{"xacro_fatal_helper", "xacro_fatal_helper", {}, meios::diagnostic_code::expression_error},
        agreement_probe{"format_mapping_loaded", "format_mapping_loaded", {}},
        agreement_probe{"property_chain_deeper_than_depth_ceiling", "property_chain_deeper_than_depth_ceiling", {}},
        agreement_probe{"property_chain_arithmetic_deep", "property_chain_arithmetic_deep", {}},
        agreement_probe{"include_namespace_not_text", "include_namespace_not_text", {}, meios::diagnostic_code::xacro_structural_error},
        agreement_probe{"container_text_seams", "container_text_seams", {}},
        agreement_probe{"yaml_dates_read_as_dates", "yaml_dates_read_as_dates", {}},
        agreement_probe{"yaml_dates_compared", "yaml_dates_compared", {}},
        agreement_probe{"yaml_date_impossible", "yaml_date_impossible", {}, meios::diagnostic_code::expression_error},
        agreement_probe{"yaml_date_ordered_against_text", "yaml_date_ordered_against_text", {}, meios::diagnostic_code::expression_error},
        agreement_probe{"untaken_arm_malformed", "untaken_arm_malformed", {}, meios::diagnostic_code::expression_error},
        agreement_probe{"untaken_loop_body_malformed", "untaken_loop_body_malformed", {}, meios::diagnostic_code::expression_error},
        agreement_probe{"untaken_arm_undefined_name", "untaken_arm_undefined_name", {}},
};

}

#endif
