#include "eval_parser.h"
#include "eval_math_result.h"
#include "eval_numeric_ops.h"

#include "meios/xacro/value.h"

#include <cmath>

namespace meios::detail
{
namespace
{

value checked(parser &p, bool nan_input, bool finite_input, double result)
{
    if((std::isnan(result) && !nan_input) || (std::isinf(result) && finite_input))
        return p.fail("the expression result is not a finite number");
    return real_result(p, result);
}

}

value math_result(parser &p, math_fn fn, double input)
{
    return checked(p, std::isnan(input), std::isfinite(input), fn(input));
}

value math_result(parser &p, binary_math_fn fn, double first, double second)
{
    const bool nan_input = std::isnan(first) || std::isnan(second);
    return checked(p, nan_input, std::isfinite(first) && std::isfinite(second), fn(first, second));
}

}
