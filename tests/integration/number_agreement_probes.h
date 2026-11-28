#ifndef HPP_GUARD_MEIOS_TESTS_NUMBER_AGREEMENT_PROBES_H
#define HPP_GUARD_MEIOS_TESTS_NUMBER_AGREEMENT_PROBES_H

#include "agreement_probes.h"

#include <vector>

namespace differential
{

// Spelled exactly as number_agreement_probes.py spells them, at the same positions.
inline const std::vector<agreement_probe> number_agreement_probes{
        agreement_probe{"integer_literal_wide", "integer_literal_wide", {}},
        agreement_probe{"wide_integer_compared", "wide_integer_compared", {}},
        agreement_probe{"wide_integer_condition", "wide_integer_condition", {}},
        agreement_probe{"wide_integer_compared_with_real", "wide_integer_compared_with_real", {}},
        agreement_probe{"wide_integer_negated", "wide_integer_negated", {}},
        agreement_probe{"wide_integer_added", "wide_integer_added", {}},
        agreement_probe{"wide_integer_doubled", "wide_integer_doubled", {}},
        agreement_probe{"wide_integer_read_by_name_added", "wide_integer_read_by_name_added", {}},
        agreement_probe{"integer_power_beyond_64_bits", "integer_power_beyond_64_bits", {}},
        agreement_probe{"wide_integer_squared", "wide_integer_squared", {}},
        agreement_probe{"wide_integer_floor_division", "wide_integer_floor_division", {}},
        agreement_probe{"wide_integer_modulo", "wide_integer_modulo", {}},
        agreement_probe{"wide_integer_halved", "wide_integer_halved", {}},
        agreement_probe{"wide_integer_divided", "wide_integer_divided", {}},
        agreement_probe{"wide_integer_beside_real", "wide_integer_beside_real", {}},
        agreement_probe{"wide_integer_real_power", "wide_integer_real_power", {}},
        agreement_probe{"real_floored_beyond_64_bits", "real_floored_beyond_64_bits", {}},
        agreement_probe{"real_floor_division", "real_floor_division", {}},
        agreement_probe{"real_remainder_zero_sign", "real_remainder_zero_sign", {}},
        agreement_probe{"integer_literal_leading_zero", "integer_literal_leading_zero", {}, meios::diagnostic_code::expression_error},
        agreement_probe{"number_literal_forms", "number_literal_forms", {}},
        agreement_probe{"number_literal_wide_prefixed", "number_literal_wide_prefixed", {}},
        agreement_probe{"number_literal_separator_doubled", "number_literal_separator_doubled", {}, meios::diagnostic_code::expression_error},
        agreement_probe{"number_literal_separator_leading_zero", "number_literal_separator_leading_zero", {}, meios::diagnostic_code::expression_error},
        agreement_probe{"number_literal_digit_outside_base", "number_literal_digit_outside_base", {}, meios::diagnostic_code::expression_error},
};

}

#endif
