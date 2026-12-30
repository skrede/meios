#ifndef HPP_GUARD_MEIOS_MODEL_LOAD_LOAD_RESULT_H
#define HPP_GUARD_MEIOS_MODEL_LOAD_LOAD_RESULT_H

#include "meios/diagnostic/completeness.h"
#include "meios/diagnostic/captured_diagnostic.h"

#include "meios/model/model.h"

#include <vector>

namespace meios
{

struct load_result
{
    model<double> robot;
    std::vector<captured_diagnostic> diagnostics;
    completeness claims;
};

struct load_summary
{
    std::vector<captured_diagnostic> diagnostics;
    completeness claims;
};

}

#endif
