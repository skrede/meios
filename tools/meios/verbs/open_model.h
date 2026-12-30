#ifndef HPP_GUARD_MEIOS_CLI_OPEN_MODEL_H
#define HPP_GUARD_MEIOS_CLI_OPEN_MODEL_H

#include "verbs.h"
#include "verb_io.h"
#include "document_format.h"

#include "meios/model/model.h"

#include "meios/diagnostic/topology_policy.h"

#include <optional>

namespace meios::cli
{

struct opened_model
{
    model<double> robot;
    document_format format;
};

// The policy concerns URDF alone: the SDF reader refuses a loop and a second parent itself, and there each floating root
// is a root of its own.
std::optional<opened_model> open_model(const verb_context &ctx, topology_policy topology, verb_io &io);

}

#endif
