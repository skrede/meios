#ifndef HPP_GUARD_MEIOS_CLI_DOCUMENT_FORMAT_H
#define HPP_GUARD_MEIOS_CLI_DOCUMENT_FORMAT_H

#include <filesystem>

namespace meios::cli
{

enum class document_format
{
    urdf,
    sdf
};

// A file that cannot be read, or has no root element, counts as URDF, whose load then says what is wrong with it.
document_format format_of(const std::filesystem::path &path);

}

#endif
