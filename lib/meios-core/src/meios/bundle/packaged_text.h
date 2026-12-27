#ifndef HPP_GUARD_MEIOS_CORE_BUNDLE_PACKAGED_TEXT_H
#define HPP_GUARD_MEIOS_CORE_BUNDLE_PACKAGED_TEXT_H

#include "meios/io/unpacked_lookup.h"

#include <string>
#include <vector>
#include <optional>
#include <filesystem>
#include <string_view>

// A path below an unpacked tree is gone when its layer is, so whatever outlives the layer names the file by package.
namespace meios::detail
{

struct packaged_path
{
    std::string text;
    std::filesystem::path root;
};

struct packaged_content
{
    std::string text;
    std::vector<packaged_path> paths;
};

std::optional<std::string> packaged_file(const unpacked_trees &trees, const std::filesystem::path &file);

// The text is one path as an asset reference holds it. Empty where it lies in no tree or climbs out of one.
std::optional<std::string> packaged_reference(const unpacked_trees &trees, std::string_view path);

// Each path a text holds, up to a blank or a byte no portable name holds, a `file://` in front of it included. A path
// that climbs out of its tree names no package and is left as it is.
packaged_content packaged_text(const unpacked_trees &trees, const std::string &text);

}

#endif
