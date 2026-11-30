#ifndef HPP_GUARD_MEIOS_CORE_URDF_YAML_PACKAGE_RESOURCE_H
#define HPP_GUARD_MEIOS_CORE_URDF_YAML_PACKAGE_RESOURCE_H

#include "yaml_resource.h"

#include "meios/io/text_reader.h"
#include "meios/io/path_grammar.h"
#include "meios/io/source_stack.h"
#include "meios/io/layer_package.h"
#include "meios/io/source_lookup.h"
#include "meios/io/resolved_asset.h"
#include "meios/io/text_reader_operations.h"

#include "meios/diagnostic/level.h"
#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/diagnostic_code.h"
#include "meios/diagnostic/source_location.h"

#include <string>
#include <cstddef>
#include <utility>
#include <optional>
#include <algorithm>
#include <string_view>

namespace meios::detail::yaml_package
{

constexpr std::string_view package_prefix = "package://";
constexpr std::string_view find_prefix    = "$(find ";

struct package_ref
{
    std::string package;
    std::string relative;
};

inline bool matches(std::string_view spec)
{
    return spec.starts_with(package_prefix) || spec.starts_with(find_prefix);
}

inline bool separator(char c)
{
    return c == '/' || c == '\\';
}

// Both splitters refuse what the asset grammar refuses: no divider, an empty package half, an
// empty relative half, and a relative half opening on a further separator. A package half of dots
// alone refuses as well, and so does a find's package half holding a separator.
inline std::optional<package_ref> package_split(std::string_view spec)
{
    spec.remove_prefix(package_prefix.size());
    const std::size_t slash = spec.find('/');
    if(slash == std::string_view::npos || slash == 0 || slash + 1 == spec.size() || spec[slash + 1] == '/' || only_dots(spec.substr(0, slash)))
        return std::nullopt;
    return package_ref{std::string(spec.substr(0, slash)), std::string(spec.substr(slash + 1))};
}

inline std::optional<package_ref> find_split(std::string_view spec)
{
    spec.remove_prefix(find_prefix.size());
    const std::size_t close        = spec.find(')');
    const std::string_view package = spec.substr(0, close);
    if(close == std::string_view::npos || package.empty() || only_dots(package) || std::ranges::any_of(package, separator))
        return std::nullopt;
    const std::string_view rest = spec.substr(close + 1);
    if(rest.size() < 2 || !separator(rest.front()) || separator(rest[1]))
        return std::nullopt;
    return package_ref{std::string(package), std::string(rest.substr(1))};
}

inline std::string_view package_half(std::string_view spec)
{
    const bool url = spec.starts_with(package_prefix);
    spec.remove_prefix(url ? package_prefix.size() : find_prefix.size());
    return spec.substr(0, spec.find(url ? '/' : ')'));
}

inline std::string_view malformed_reason(std::string_view spec)
{
    const std::string_view package = package_half(spec);
    if(only_dots(package))
        return ": a package is named by its name alone, and this name is only dots";
    if(spec.starts_with(find_prefix) && std::ranges::any_of(package, separator))
        return ": a package is named by its name alone, and this name holds a path separator";
    return "";
}

inline void report_failure(std::string_view subject, const operation_failure &cause, log_sink &log)
{
    log.log(level::error, diagnostic_code::cannot_open, source_location{}, cause,
            "cannot " + std::string(to_string(cause.operation)) + " resource \"" + std::string(subject) + "\": " + cause.native.message());
}

inline void report_failure(std::string_view subject, const text_read_failure &failure, log_sink &log)
{
    log.log(level::error, diagnostic_code::cannot_open, source_location{}, failure.cause, "cannot read resource \"" + std::string(subject) + "\": " + read_failure_reason(failure));
}

inline text_resource_result consume(text_read_result text, std::string_view subject, log_sink &log)
{
    if(text)
        return std::move(*text);
    if(text.error().kind == text_read_failure_kind::too_large)
        return unexpected<text_resource_failure>(text_resource_failure::exhausted);
    report_failure(subject, text.error(), log);
    return unexpected<text_resource_failure>(text_resource_failure::unreachable);
}

inline std::optional<resolved_asset> locate(std::string_view spec, const package_ref &ref, source_stack &sources, log_sink &log)
{
    source_lookup_result hit = sources.try_locate(ref.package, ref.relative, log);
    if(!hit)
    {
        report_failure(spec, hit.error(), log);
        return std::nullopt;
    }
    if(!*hit)
    {
        log.log(level::error, diagnostic_code::unresolved_asset, source_location{}, "could not resolve resource \"" + std::string(spec) + '"');
        return std::nullopt;
    }
    if(const std::optional<operation_failure> refused = refuse_written_join(ref.relative, **hit))
    {
        report_failure(spec, *refused, log);
        return std::nullopt;
    }
    return std::move(**hit);
}

// A layer serving bytes reports the relative as the spec spelled it, so a parent step is folded here
// to name the file it served; a layer naming paths reports a canonical relative, which this leaves as it is.
inline text_read_result read(const resolved_asset &asset, const text_reader_operations &operations, std::size_t maximum)
{
    if(asset.source_root() && asset.source_relative())
        return read_text_file_under(*asset.source_root(), asset.source_relative()->lexically_normal(), operations, maximum);
    return read_text_file(asset.path(), operations, maximum);
}

inline text_resource_result fetch(std::string_view spec, source_stack &sources, log_sink &log, const text_reader_operations &operations, std::size_t maximum)
{
    const std::optional<package_ref> ref = spec.starts_with(package_prefix) ? package_split(spec) : find_split(spec);
    if(!ref)
    {
        log.log(level::error, diagnostic_code::malformed_asset_uri, source_location{},
                "malformed package resource spec \"" + std::string(spec) + '"' + std::string(malformed_reason(spec)));
        return unexpected<text_resource_failure>(text_resource_failure::unreachable);
    }
    const std::optional<resolved_asset> hit = locate(spec, *ref, sources, log);
    if(!hit)
        return unexpected<text_resource_failure>(text_resource_failure::unreachable);
    return consume(read(*hit, operations, maximum), hit->path().string(), log);
}

}

#endif
