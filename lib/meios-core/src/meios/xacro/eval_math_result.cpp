#include "eval_parser.h"
#include "eval_math_result.h"

#include "meios/xacro/value.h"

#include <optional>

namespace meios::detail
{

value math_result(parser &p, double number)
{
    if(const std::optional<value> made = value::make_real(number))
        return *made;
    return p.fail("the expression result is not a finite number");
}

}
