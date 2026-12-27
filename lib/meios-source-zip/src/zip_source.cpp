#include "meios/source_zip/zip_source.h"

#include "zip_state.h"

#include "meios/io/entry_name.h"

#include "meios/expected.h"

#include "meios/diagnostic/operation_failure.h"

#include <memory>
#include <string>
#include <vector>
#include <utility>
#include <optional>
#include <filesystem>
#include <string_view>

namespace meios
{

namespace
{

// The package is unpacked before the path is looked up, so one that failed fails a lookup of a file it does not hold.
source_lookup_result served(detail::zip_state &state, std::string_view package, std::string_view relative)
{
    if(state.opened() && state.index().package(package) == nullptr)
        return std::optional<resolved_asset>{};
    if(const expected<void, operation_failure> unpacked = state.unpacked(package); !unpacked)
        return unexpected<operation_failure>(unpacked.error());
    const std::optional<std::string> rest = state.index().rest_of(package, relative);
    if(!rest)
        return std::optional<resolved_asset>{};
    if(const expected<void, operation_failure> sound = state.sound(package, *rest); !sound)
        return unexpected<operation_failure>(sound.error());
    std::filesystem::path inside = detail::entry_path(package);
    if(!rest->empty())
        inside /= detail::entry_path(*rest);
    return std::optional{resolved_asset{state.root() / inside, state.root(), inside}};
}

}

zip_source::zip_source(zip_input input, zip_layout layout, log_sink &log)
        : zip_source(std::move(input), std::move(layout), zip_options(), log)
{
}

zip_source::zip_source(zip_input input, zip_layout layout, const zip_options &options, log_sink &log)
        : m_state(std::make_unique<detail::zip_state>(std::move(input), layout, options, log))
{
}

zip_source::zip_source(zip_source &&) noexcept            = default;
zip_source &zip_source::operator=(zip_source &&) noexcept = default;
zip_source::~zip_source()                                 = default;

bool zip_source::opened() const
{
    return m_state->opened();
}

capability_descriptor zip_source::capabilities()
{
    return {source_kind::directory, true};
}

std::optional<resolved_asset> zip_source::locate(std::string_view package, std::string_view relative)
{
    m_state->log_remembered(package);
    source_lookup_result found = served(*m_state, package, relative);
    if(found)
        return std::move(*found);
    if(const std::optional<std::string> rest = m_state->index().rest_of(package, relative))
        if(const detail::zip_failure *damage = m_state->damage_of(package, *rest))
            m_state->log(*damage);
    return std::nullopt;
}

source_lookup_result zip_source::try_locate(std::string_view package, std::string_view relative)
{
    return served(*m_state, package, relative);
}

bool zip_source::answers(std::string_view package, std::string_view relative) const
{
    const std::optional<std::string> rest = m_state->index().rest_of(package, relative);
    return rest && m_state->damage_of(package, *rest) == nullptr;
}

std::optional<std::filesystem::path> zip_source::path_of(std::string_view package, std::string_view relative) const
{
    const source_lookup_result found = served(*m_state, package, relative);
    return found && *found ? std::optional{(*found)->path()} : std::nullopt;
}

std::vector<std::string> zip_source::packages() const
{
    return m_state->index().packages();
}

detail::layer_statement detail::layer_traits<zip_source>::statement(const zip_source &source)
{
    if(!source.opened())
        return {};
    return {{source.m_state->root()}, {source.m_state->root()}};
}

detail::held_tree detail::layer_traits<zip_source>::unpacked(const zip_source &source)
{
    if(!source.opened())
        return std::nullopt;
    return *source.m_state;
}

std::optional<detail::blamed_failure> detail::layer_traits<zip_source>::blamed(const zip_source &source)
{
    return source.m_state->blamed();
}

}
