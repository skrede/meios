#ifndef HPP_GUARD_MEIOS_IO_ENTRY_NAME_H
#define HPP_GUARD_MEIOS_IO_ENTRY_NAME_H

#include <string>
#include <optional>
#include <filesystem>
#include <string_view>

namespace meios::detail
{

enum class entry_name_fault
{
    empty,
    backslash,
    drive,
    rooted,
    climbing,
    malformed,
    control,
    character,
    trimmed,
    reserved,
    dot,
    empty_element,
};

// Each phrase reads after "the name".
std::string_view to_string(entry_name_fault fault);

// APPNOTE 4.4.17: a stored name holds no drive letter or leading slash and separates elements by forward slashes alone.
// Judged on bytes, since std::filesystem::path reads one name differently on each platform.
std::optional<entry_name_fault> escaping_fault(std::string_view name);

// Faults that leave a name safe but not storable on every platform, or a second spelling of another name.
std::optional<entry_name_fault> unportable_fault(std::string_view name);

// Lowers ASCII letters alone. Two names equal once folded are one file on a disk that folds case.
std::string folded_name(std::string_view name);

// The one way a name becomes a path: a narrow string would be read in the active code page on Windows.
std::filesystem::path entry_path(std::string_view name);

}

#endif
