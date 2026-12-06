// The negative case next door names a core-private header, and a missing header would satisfy its WILL_FAIL
// for the wrong reason; this control compiles the same header in ALL, so a broken include path turns red.
#include "meios/xacro/eval_session.h"

int main()
{
    const meios::evaluator_limits ceilings;
    meios::detail::eval_session session(ceilings);
    return session.span_depth == 0 ? 0 : 1;
}
