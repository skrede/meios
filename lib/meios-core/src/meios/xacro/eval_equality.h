#ifndef HPP_GUARD_MEIOS_XACRO_EVAL_EQUALITY_H
#define HPP_GUARD_MEIOS_XACRO_EVAL_EQUALITY_H

#include "eval_parser.h"

#include "meios/xacro/value.h"

namespace meios::detail
{

// Python's ==, where value's own comparison is strict about kind, origin mark and key order. Charges one evaluation step
// per pair it visits and more where the pair holds a long text or a key is looked up among many; a refused charge answers
// false with the parser refused.
bool python_equal(parser &p, const value &a, const value &b);

bool holds_container(const value &one);

}

#endif
