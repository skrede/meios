#ifndef HPP_GUARD_MEIOS_XACRO_INCLUDE_LANDING_H
#define HPP_GUARD_MEIOS_XACRO_INCLUDE_LANDING_H

#include "expand_context.h"
#include "include_target.h"

#include <pugixml.hpp>

namespace meios::detail
{

bool include_landing(expand_ctx &ctx, pugi::xml_node in, const include_target &target, pugi::xml_node out);

}

#endif
