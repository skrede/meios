#ifndef HPP_GUARD_MEIOS_CORE_IO_TRIMMED_ELEMENT_H
#define HPP_GUARD_MEIOS_CORE_IO_TRIMMED_ELEMENT_H

#include "meios/diagnostic/operation_failure.h"

#include <optional>
#include <filesystem>
#include <system_error>

namespace meios::detail
{

// The Win32 path interfaces drop the dots and spaces that end an element, so there `p.` names `p`.
bool element_trimmed_by_host();

bool trimmed_element(const std::filesystem::path &element);

// A spelling through a trimmed element answers as a missing file where the host trims, so it names nothing there,
// as on a host that keeps the name.
std::optional<operation_failure> refuse_trimmed(const std::filesystem::path &spelled, bool trims);

// std::filesystem::status and weakly_canonical answering a trimmed element as absent where the rule holds, as a host
// that keeps the name answers it; the forms without the rule ask the host.
std::filesystem::file_status status_as_kept(const std::filesystem::path &path, bool trims, std::error_code &error);

std::filesystem::file_status status_as_kept(const std::filesystem::path &path, std::error_code &error);

std::filesystem::path weakly_canonical_as_kept(const std::filesystem::path &path, bool trims, std::error_code &error);

std::filesystem::path weakly_canonical_as_kept(const std::filesystem::path &path, std::error_code &error);

}

#endif
