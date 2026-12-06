#include "host_walk.h"
#include "beside_containment.h"

#include <optional>
#include <filesystem>
#include <system_error>

namespace meios::detail
{

namespace
{

bool absent(const std::filesystem::file_status &status, const std::error_code &error)
{
    return status.type() == std::filesystem::file_type::not_found || error == std::errc::no_such_file_or_directory || error == std::errc::not_a_directory;
}

}

std::optional<std::filesystem::path> beside_link(const std::filesystem::path &directory, const std::filesystem::path &spec)
{
    const std::filesystem::path normal = spec.lexically_normal();
    if(directory.empty() || spec.has_root_path() || normal.empty() || *normal.begin() == std::filesystem::path(".."))
        return std::nullopt;
    return directory / spec;
}

expected<std::optional<std::filesystem::path>, operation_failure> first_beside_link(const std::filesystem::path &directory, const std::filesystem::path &spec)
{
    if(!beside_link(directory, spec))
        return std::optional<std::filesystem::path>{};
    std::filesystem::path prefix = directory;
    for(const std::filesystem::path &element : spec)
    {
        prefix /= element;
        std::error_code error;
        const std::filesystem::file_status status = std::filesystem::symlink_status(prefix, error);
        if(absent(status, error))
            return std::optional<std::filesystem::path>{};
        if(error)
            return unexpected<operation_failure>({operation_kind::status, error});
        if(is_link(status))
            return std::optional{prefix};
    }
    return std::optional<std::filesystem::path>{};
}

}
