#ifndef HPP_GUARD_MEIOS_SOURCE_ZIP_ZIP_OPTIONS_H
#define HPP_GUARD_MEIOS_SOURCE_ZIP_ZIP_OPTIONS_H

#include <cstdint>

namespace meios
{

inline constexpr std::uint64_t default_zip_file_bytes  = 1'073'741'824;
inline constexpr std::uint64_t default_zip_total_bytes = 4'294'967'296;
inline constexpr std::uint64_t default_zip_entries     = 65'536;

// What an archive may cost once unpacked, as it declares it itself; one byte or entry more refuses it. A ceiling given
// as zero takes its default, so no spelling means unbounded.
struct zip_options
{
    zip_options()
            : file_bytes(default_zip_file_bytes)
            , total_bytes(default_zip_total_bytes)
            , entries(default_zip_entries)
    {
    }

    std::uint64_t file_bytes;
    std::uint64_t total_bytes;
    // Folders the archive lists count too.
    std::uint64_t entries;
};

}

#endif
