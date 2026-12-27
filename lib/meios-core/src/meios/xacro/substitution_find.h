#ifndef HPP_GUARD_MEIOS_XACRO_SUBSTITUTION_FIND_H
#define HPP_GUARD_MEIOS_XACRO_SUBSTITUTION_FIND_H

#include "meios/diagnostic/operation_failure.h"

#include <string>
#include <vector>
#include <cstddef>
#include <optional>
#include <filesystem>
#include <string_view>

namespace meios::detail
{

struct subst_ctx;

// `directory` is the text the find rendered and `located` the absolute directory the answering layer named, at rank
// `layer`; a byte-served or refused package has neither. `in_span` marks a find that does not lead the filename.
struct found_package
{
    std::string package;
    std::string directory;
    bool byte_served;
    std::optional<operation_failure> refusal;
    bool in_span;
    std::size_t layer;
    std::filesystem::path located;
};

struct include_record
{
    std::vector<found_package> found;
    std::size_t span_offset;
};

std::optional<std::string> cmd_find(subst_ctx &ctx, std::string_view rest);

std::string names_no_directory(std::string_view package);

}

#endif
