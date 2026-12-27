#ifndef HPP_GUARD_MEIOS_URDF_LOAD_DISPLAY_H
#define HPP_GUARD_MEIOS_URDF_LOAD_DISPLAY_H

#include "meios/urdf/load_result.h"

#include "meios/diagnostic/load_error.h"
#include "meios/diagnostic/expansion_error.h"

#include "meios/expected.h"

namespace meios
{

class source_stack;

namespace detail
{

// For the public exits alone, after a driver has read its claims and its first error from the records: what is returned
// then names an unpacked file by its entry whichever driver wrote the path. Neither unpacks anything.
expected<load_result, load_error> shown_outcome(expected<load_result, load_error> outcome, const source_stack &sources);

expansion_error shown_error(expansion_error error, const source_stack &sources);

}

}

#endif
