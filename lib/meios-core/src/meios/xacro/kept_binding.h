#ifndef HPP_GUARD_MEIOS_XACRO_KEPT_BINDING_H
#define HPP_GUARD_MEIOS_XACRO_KEPT_BINDING_H

#include <map>
#include <string>
#include <cstddef>

namespace meios::detail
{

// A namespace declaration written on the elements inserted under it, since the element they land in binds the name to
// another value; `held` is what they would inherit without it. An id is never used twice, so a binding that has ended
// is not mistaken for a later one. One that brings an earlier value back has that binding's id as its origin, 0 where
// the value is the landing element's own; any other is its own origin. One whose value equals `held` is not
// written: it only tells a definition stored under it which binding it saw.
struct kept_binding
{
    std::string name;
    std::string value;
    std::string held;
    std::size_t id;
    std::size_t origin;
};

struct binding_mark
{
    std::size_t id;
    std::size_t origin;
};

// The innermost kept binding of each name in force where a macro or a block was written.
using binding_marks = std::map<std::string, binding_mark>;

}

#endif
