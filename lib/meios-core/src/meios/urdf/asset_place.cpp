#include "asset_uri.h"
#include "asset_place.h"

#include "meios/io/trimmed_element.h"
#include "meios/io/directory_source.h"

#include "meios/xacro/include_locate.h"

#include <string>
#include <optional>
#include <filesystem>
#include <system_error>

namespace meios::detail
{

asset_place place_of(const std::filesystem::path &document)
{
    return {document, absolute_base(document).parent_path()};
}

bool same_place(const asset_place &one, const asset_place &other)
{
    std::error_code error;
    return one.directory == other.directory || std::filesystem::equivalent(one.directory, other.directory, error);
}

place_answer probe_candidate(const std::filesystem::path &candidate, const std::filesystem::path &document, const parse_context &ctx)
{
    const beside_probe probe = probe_contained(first_container(candidate, document, ctx));
    if(!probe.hit)
        return {std::nullopt, probe.cause, probe.uncontained};
    std::error_code error;
    if(!std::filesystem::is_regular_file(status_as_kept(probe.hit->path(), error)))
        return {std::nullopt, std::nullopt, false};
    return {probe.hit->path(), std::nullopt, false};
}

place_answer probe_place(const asset_place &place, const std::string &uri, const parse_context &ctx)
{
    return probe_candidate(place.directory / uri, place.document, ctx);
}

}
