#ifndef HPP_GUARD_MEIOS_XACRO_INCLUDE_LANDING_H
#define HPP_GUARD_MEIOS_XACRO_INCLUDE_LANDING_H

#include "expand_context.h"
#include "include_locate.h"
#include "include_target.h"

#include <pugixml.hpp>

#include <string>

namespace meios::detail
{

beside_probe probe_landing(const expand_ctx &ctx, const include_target &target, const std::string &written);

// A probe that found nothing is a missing include where the target lands.
bool enter_landed(expand_ctx &ctx, pugi::xml_node in, const beside_probe &probe, const include_target &target, pugi::xml_node out);

// Only what the author wrote after the directory a find located, or after an absolute filename's root, is a pattern.
std::string landing_pattern(const include_target &target);

bool include_landing(expand_ctx &ctx, pugi::xml_node in, const include_target &target, pugi::xml_node out);

}

#endif
