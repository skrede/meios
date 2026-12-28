#ifndef HPP_GUARD_MEIOS_SOURCE_ZIP_ZIP_OPTIONS_H
#define HPP_GUARD_MEIOS_SOURCE_ZIP_ZIP_OPTIONS_H

#include <cstdint>

namespace meios
{

inline constexpr std::uint64_t default_zip_file_bytes  = 1'073'741'824;
inline constexpr std::uint64_t default_zip_total_bytes = 4'294'967'296;
inline constexpr std::uint64_t default_zip_entries     = 65'536;

// What an entry costs whose data does not inflate, ends early or fails its checksum. Under refuses_entry its package is
// served without it: unpacking gives one warning that names it, and a lookup of that entry alone fails. Whatever else an
// archive or a package is refused for, an entry holding more data than it declares among it, refuses under both.
enum class zip_damage
{
    refuses_package,
    refuses_entry,
};

// What an archive may cost once unpacked, as it declares it itself; one byte or entry more refuses it. A ceiling given
// as zero takes its default, so no spelling means unbounded. Whatever the ceilings, a name of more than 128 elements
// refuses the archive.
struct zip_options
{
    zip_options()
            : damage(zip_damage::refuses_package)
            , file_bytes(default_zip_file_bytes)
            , total_bytes(default_zip_total_bytes)
            , entries(default_zip_entries)
    {
    }

    zip_damage damage;
    std::uint64_t file_bytes;
    std::uint64_t total_bytes;
    // Folders the archive lists count too. Those its names imply and it does not list have a count of their own, held to
    // the same number.
    std::uint64_t entries;
};

}

#endif
