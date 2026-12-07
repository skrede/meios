#ifndef HPP_GUARD_MEIOS_IO_BUNDLE_SOURCE_H
#define HPP_GUARD_MEIOS_IO_BUNDLE_SOURCE_H

#include "meios/io/source_lookup.h"
#include "meios/io/package_source.h"
#include "meios/io/resolved_asset.h"

#include "meios/diagnostic/log_sink.h"

#include <functional>
#include <optional>
#include <filesystem>
#include <string_view>

namespace meios
{

// Refuses any file outside the root, one reached through a link out of it included, since a bundle holds every file it
// serves; a name leading out of the root to nothing is a miss.
class bundle_source
{
public:
    bundle_source(std::filesystem::path root, log_sink &log);

    capability_descriptor capabilities() const;

    std::optional<resolved_asset> locate(std::string_view package, std::string_view relative);

    source_lookup_result try_locate(std::string_view package, std::string_view relative);

    std::optional<std::filesystem::path> path_of(std::string_view package,
                                                 std::string_view relative) const;

    bool answers(std::string_view package, std::string_view relative) const;

private:
    std::filesystem::path m_root;
    std::reference_wrapper<log_sink> m_log;
};

}

#endif
