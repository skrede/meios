#ifndef HPP_GUARD_MEIOS_CORE_BUNDLE_BUNDLE_DETAIL_H
#define HPP_GUARD_MEIOS_CORE_BUNDLE_BUNDLE_DETAIL_H

#include "meios/diagnostic/log_sink.h"

#include <string>
#include <optional>
#include <filesystem>
#include <string_view>

namespace meios::detail
{

// An outside reference is absolute or climbs out of the document's directory: it has no place in the bundle's own tree,
// so rel is its file name alone and its directory has to come from the file it resolved to.
struct parsed_reference
{
    std::string pkg;
    std::string rel;
    bool is_texture;
    bool outside;
};

// Splits the original reference, never the resolved path; a relative path below the document buckets, normalized, under
// the bundle's synthetic package. It reports nothing, because two call sites reach it for one reference.
std::optional<parsed_reference> parse_reference(std::string_view original, bool is_texture,
                                                std::string_view bundle_name);

std::string layout_dest(bool is_texture, std::string_view pkg_dir, std::string_view rel);

std::string bundle_uri(std::string_view bundle_name, std::string_view dest);

// A bare "material.mtl" beside package://pkg/dir/base.obj becomes package://pkg/dir/material.mtl; an explicit
// package:// or model:// ref passes through.
std::string compose_child_reference(std::string_view ref, std::string_view pkg,
                                    std::string_view rel_dir);

std::string extension_of(const std::filesystem::path &source);

std::filesystem::path source_root_of(const std::filesystem::path &resolved, std::string_view rel);

// The weakly_canonical generic form, so one logical root hashes identically whatever its separators or ./.. noise.
std::string normal_root(const std::filesystem::path &root);

std::string collision_suffix(const std::filesystem::path &root);

}

#endif
