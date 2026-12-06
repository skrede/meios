#include "trimmed_element.h"

#include <algorithm>
#include <system_error>

namespace meios::detail
{

bool element_trimmed_by_host()
{
    return std::filesystem::path::preferred_separator == '\\';
}

bool trimmed_element(const std::filesystem::path &element)
{
    const std::filesystem::path::string_type &spelled = element.native();
    if(spelled.empty() || element == "." || element == "..")
        return false;
    return spelled.back() == std::filesystem::path::value_type{'.'} || spelled.back() == std::filesystem::path::value_type{' '};
}

std::optional<operation_failure> refuse_trimmed(const std::filesystem::path &spelled, bool trims)
{
    const std::filesystem::path relative = spelled.relative_path();
    if(!trims || std::ranges::none_of(relative, [](const std::filesystem::path &element) { return trimmed_element(element); }))
        return std::nullopt;
    return operation_failure{operation_kind::status, std::make_error_code(std::errc::no_such_file_or_directory)};
}

std::filesystem::file_status status_as_kept(const std::filesystem::path &path, bool trims, std::error_code &error)
{
    if(!refuse_trimmed(path, trims))
        return std::filesystem::status(path, error);
    error = std::make_error_code(std::errc::no_such_file_or_directory);
    return std::filesystem::file_status(std::filesystem::file_type::not_found);
}

std::filesystem::file_status status_as_kept(const std::filesystem::path &path, std::error_code &error)
{
    return status_as_kept(path, element_trimmed_by_host(), error);
}

std::filesystem::path weakly_canonical_as_kept(const std::filesystem::path &path, bool trims, std::error_code &error)
{
    if(!refuse_trimmed(path, trims))
        return std::filesystem::weakly_canonical(path, error);
    std::filesystem::path kept = path.root_path();
    std::filesystem::path absent;
    for(const std::filesystem::path &element : path.relative_path())
        (absent.empty() && !trimmed_element(element) ? kept : absent) /= element;
    return (std::filesystem::weakly_canonical(kept, error) / absent).lexically_normal();
}

std::filesystem::path weakly_canonical_as_kept(const std::filesystem::path &path, std::error_code &error)
{
    return weakly_canonical_as_kept(path, element_trimmed_by_host(), error);
}

}
