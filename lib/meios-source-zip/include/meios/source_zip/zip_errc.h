#ifndef HPP_GUARD_MEIOS_SOURCE_ZIP_ZIP_ERRC_H
#define HPP_GUARD_MEIOS_SOURCE_ZIP_ZIP_ERRC_H

#include <type_traits>
#include <system_error>

namespace meios
{

// Why a zip source fails a lookup. What the operating system refused, a full disk among it, keeps the system's own code.
enum class zip_errc
{
    refused_archive = 1,
    damaged_package,
    damaged_entry,
    oversized_entry,
    colliding_entry,
};

const std::error_category &zip_category() noexcept;

std::error_code make_error_code(zip_errc error) noexcept;

}

template<>
struct std::is_error_code_enum<meios::zip_errc> : std::true_type
{
};

#endif
