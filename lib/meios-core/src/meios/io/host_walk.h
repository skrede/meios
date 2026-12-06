#ifndef HPP_GUARD_MEIOS_CORE_IO_HOST_WALK_H
#define HPP_GUARD_MEIOS_CORE_IO_HOST_WALK_H

#include "meios/diagnostic/operation_failure.h"

#include <vector>
#include <optional>
#include <filesystem>
#include <system_error>

namespace meios::detail
{

// The platform reduces `x/..` before the filesystem is asked, so no link `x` names is walked for it. A function, not
// a constant, because MSVC refuses a constant condition under /W4 /WX (C4127).
bool parent_step_reduced_lexically();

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

// A symbolic link, and under Microsoft's standard library also a junction, which that library reports as a file type
// of its own rather than as a symbolic link.
bool is_link(std::filesystem::file_status status);

struct walked_link
{
    std::filesystem::path target;
    std::filesystem::path spelling;
};

struct walked_landing
{
    std::vector<walked_link> links;
    // Unset when a link the walk descends into cannot be read.
    std::optional<std::vector<walked_link>> descended;
    std::optional<std::filesystem::path> landing;
};

// Records each link a parent step climbs out of and each link descended into, in the order passed; a host that reduces
// the step lexically answers the lexical form alone, and elsewhere a landing with no root, which the walk cannot start
// from, answers no landing.
walked_landing walk_landing(const std::filesystem::path &landing);

// The links met while descending a walked landing, element by element on every host; an absent element ends the
// inspection, and any other unreadable element or target answers nothing.
std::optional<std::vector<walked_link>> links_along(const std::filesystem::path &walked);

}

#endif
