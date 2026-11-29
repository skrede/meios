#include "package_link.h"
#include "path_grammar.h"
#include "beside_containment.h"

#include "meios/io/directory_source.h"

#include "meios/expected.h"

#include "meios/diagnostic/level.h"
#include "meios/diagnostic/diagnostic_code.h"
#include "meios/diagnostic/source_location.h"
#include "meios/diagnostic/operation_failure.h"

#include <string>
#include <utility>
#include <optional>
#include <filesystem>
#include <string_view>
#include <system_error>

namespace meios
{

namespace
{

std::string package_path(std::string_view package, std::string_view relative)
{
    if(package.empty())
        return std::string(relative);
    return std::string(package) + '/' + std::string(relative);
}

void log_rejected(log_sink &log, std::string_view package, std::string_view relative)
{
    log.log(level::error, diagnostic_code::uncontained_asset, source_location{},
            "rejected package path \"" + package_path(package, relative) + "\" that escapes the configured source root");
}

std::string undecided_message(std::string_view package, std::string_view relative, const operation_failure &cause)
{
    return "could not decide whether package path \"" + package_path(package, relative) + "\" stays within the configured source root: " + std::string(to_string(cause.operation)) +
            " failed: " + cause.native.message();
}

resolved_asset admitted(const detail::contained_read &read, const std::filesystem::path &candidate)
{
    return resolved_asset{read.real, read.root, read.real.lexically_relative(read.root), candidate};
}

bool is_absent(const std::error_code &error)
{
    return error == std::errc::no_such_file_or_directory || error == std::errc::not_a_directory;
}

// A layer joins the package under its root or holds it at its own base, so either way the package's
// directory is the candidate with its relative half removed.
std::filesystem::path package_directory(std::filesystem::path candidate, std::string_view relative)
{
    const std::filesystem::path elements(relative);
    for(auto element = elements.begin(); element != elements.end(); ++element)
        candidate = candidate.parent_path();
    return candidate;
}

// A link out of the root is admitted only into the sources of the package looked up, as its own manifest names it.
detail::contained_read_result contain_or_link(const std::filesystem::path &root, const std::filesystem::path &candidate, std::string_view package, std::string_view relative)
{
    detail::contained_read_result decided = detail::contain_under(root, candidate);
    if(decided && !*decided)
        decided = detail::admit_package_link(package_directory(candidate, relative), package, candidate);
    return decided;
}

}

std::optional<std::filesystem::path> detail::contained_under(const std::filesystem::path &root, const std::filesystem::path &candidate)
{
    contained_path_result result = try_contained_under(root, candidate);
    return result ? std::move(*result) : std::nullopt;
}

detail::contained_path_result detail::try_contained_under(const std::filesystem::path &root, const std::filesystem::path &candidate)
{
    contained_read_result decided = contain_under(root, candidate);
    if(!decided)
        return unexpected<operation_failure>(decided.error());
    if(!*decided)
        return std::nullopt;
    return std::optional{std::move((*decided)->real)};
}

std::optional<std::filesystem::path> detail::contained_candidate(const std::filesystem::path &root, std::string_view package, std::string_view relative, log_sink &log)
{
    const std::optional<std::filesystem::path> candidate = package_candidate(root, package, relative);
    std::optional<std::filesystem::path> real            = candidate ? detail::contained_under(root, *candidate) : std::nullopt;
    if(!real)
        log_rejected(log, package, relative);
    return real;
}

std::optional<std::filesystem::path> detail::package_candidate(const std::filesystem::path &root, std::string_view package, std::string_view relative)
{
    return join_under(root, package, relative);
}

source_lookup_result detail::try_locate_contained(const std::filesystem::path &root, const std::optional<std::filesystem::path> &candidate, std::string_view package,
                                                  std::string_view relative, log_sink &log)
{
    const contained_read_result decided = candidate ? contain_or_link(root, *candidate, package, relative) : contained_read_result{std::nullopt};
    if(!decided)
        return unexpected<operation_failure>(decided.error());
    if(!*decided)
    {
        log_rejected(log, package, relative);
        return std::optional<resolved_asset>{};
    }
    std::error_code error;
    const std::filesystem::file_status status = std::filesystem::status((*decided)->real, error);
    if(is_absent(error))
        return std::optional<resolved_asset>{};
    if(error)
        return unexpected<operation_failure>({operation_kind::status, error});
    if(!std::filesystem::exists(status))
        return std::optional<resolved_asset>{};
    return std::optional{admitted(**decided, *candidate)};
}

std::optional<resolved_asset> detail::locate_contained(const std::filesystem::path &root, const std::optional<std::filesystem::path> &candidate, std::string_view package,
                                                       std::string_view relative, log_sink &log)
{
    source_lookup_result decided = try_locate_contained(root, candidate, package, relative, log);
    if(decided)
        return std::move(*decided);
    log.log(level::error, diagnostic_code::uncontained_asset, source_location{}, decided.error(), undecided_message(package, relative, decided.error()));
    return std::nullopt;
}

bool detail::answers_contained(const std::filesystem::path &root, const std::optional<std::filesystem::path> &candidate)
{
    if(!candidate)
        return false;
    const contained_path_result real = try_contained_under(root, *candidate);
    std::error_code ec;
    return real && *real && std::filesystem::exists(**real, ec) && !ec;
}

directory_source::directory_source(std::filesystem::path root, log_sink &log)
        : m_root(detail::configured_root(root))
        , m_spelled_root(std::move(root))
        , m_log(log)
{
}

capability_descriptor directory_source::capabilities()
{
    return {source_kind::directory, false};
}

std::optional<resolved_asset> directory_source::locate(std::string_view package, std::string_view relative)
{
    const std::optional<resolved_asset> hit = detail::locate_contained(m_root, detail::package_candidate(m_root, package, relative), package, relative, m_log.get());
    if(!hit)
        return std::nullopt;
    return detail::spelled_hit(*hit, m_spelled_root, package, relative);
}

source_lookup_result directory_source::try_locate(std::string_view package, std::string_view relative)
{
    const source_lookup_result hit = detail::try_locate_contained(m_root, detail::package_candidate(m_root, package, relative), package, relative, m_log.get());
    if(!hit || !*hit)
        return hit;
    return std::optional{detail::spelled_hit(**hit, m_spelled_root, package, relative)};
}

std::optional<std::filesystem::path> directory_source::path_of(std::string_view package, std::string_view relative) const
{
    std::optional<std::filesystem::path> candidate = detail::contained_candidate(m_root, package, relative, m_log.get());
    std::error_code ec;
    if(!candidate || !std::filesystem::exists(*candidate, ec))
        return std::nullopt;
    return candidate;
}

bool directory_source::answers(std::string_view package, std::string_view relative) const
{
    return detail::answers_contained(m_root, detail::package_candidate(m_root, package, relative));
}

}
