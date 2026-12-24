#ifndef HPP_GUARD_MEIOS_XACRO_SERVED_LOOKUP_H
#define HPP_GUARD_MEIOS_XACRO_SERVED_LOOKUP_H

#include "meios/io/resolved_asset.h"

#include "meios/expected.h"

#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/operation_failure.h"

#include <cstddef>
#include <optional>
#include <string_view>

namespace meios
{
class source_stack;
}

namespace meios::detail
{

struct served_hit
{
    resolved_asset asset;
    std::size_t layer;
};

// The error arm is the containment refusal the stack ended at; every other failure moves the stack on.
using served_lookup = expected<std::optional<served_hit>, operation_failure>;

// The stack asks its layers in rank order and keeps the first answer, so the first to answer served
// it; each is asked once, since a layer reports through its own sink and a repeat repeats its records.
served_lookup locate_served(source_stack &sources, std::string_view package, std::string_view relative, log_sink &log);

}

#endif
