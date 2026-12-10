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
};

}

#endif
