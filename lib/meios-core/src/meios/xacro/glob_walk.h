#ifndef HPP_GUARD_MEIOS_XACRO_GLOB_WALK_H
#define HPP_GUARD_MEIOS_XACRO_GLOB_WALK_H

#include "glob_listing.h"

#include <string>
#include <vector>
#include <optional>
#include <filesystem>
#include <functional>
#include <string_view>

namespace meios::detail
{

// The matches are spelled relative to the listing's base with `/` between components; `charge` is called once per
// listed entry, and its refusal answers no list at all.
std::optional<std::vector<std::string>> glob_walk(const glob_listing &listing, std::string_view pattern, const std::function<bool()> &charge);

// Over the disk alone.
std::optional<std::vector<std::string>> glob_walk(const std::filesystem::path &base, std::string_view pattern, const std::function<bool()> &charge);

}

#endif
