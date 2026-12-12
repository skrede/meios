#ifndef HPP_GUARD_MEIOS_XACRO_INCLUDE_GLOB_H
#define HPP_GUARD_MEIOS_XACRO_INCLUDE_GLOB_H

#include "expand_context.h"
#include "include_target.h"

#include <pugixml.hpp>

#include <string>
#include <filesystem>

namespace meios::detail
{

// Every match is judged before any is read, so one outside the admitted directories leaves the whole include unread.
bool glob_beside(expand_ctx &ctx, pugi::xml_node in, const std::filesystem::path &anchor, const std::string &written, pugi::xml_node out);

bool glob_landing(expand_ctx &ctx, pugi::xml_node in, const include_target &target, pugi::xml_node out);

}

#endif
