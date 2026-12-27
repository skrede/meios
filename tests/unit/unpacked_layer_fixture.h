#ifndef HPP_GUARD_MEIOS_UNIT_UNPACKED_LAYER_FIXTURE_H
#define HPP_GUARD_MEIOS_UNIT_UNPACKED_LAYER_FIXTURE_H

#include "xacro_include_tree.h"
#include "unpacked_tree_fixture.h"

#include <meios/expected.h>

#include <meios/io/source_lookup.h>
#include <meios/io/unpacked_tree.h>
#include <meios/io/package_source.h>
#include <meios/io/resolved_asset.h>

#include <meios/diagnostic/operation_failure.h>

#include <memory>
#include <string>
#include <vector>
#include <utility>
#include <optional>
#include <filesystem>
#include <functional>
#include <string_view>

namespace unpacked_layer_fixture
{

struct indexed_layer
{
    std::unique_ptr<listed_tree> tree;

    static meios::capability_descriptor capabilities()
    {
        return {meios::source_kind::directory, false};
    }

    meios::source_lookup_result try_locate(std::string_view package, std::string_view relative) const
    {
        const std::filesystem::path inside = (std::filesystem::path(package) / relative).lexically_normal();
        if(package.empty() || inside.empty() || *inside.begin() != std::filesystem::path(package))
            return std::optional<meios::resolved_asset>{};
        const meios::expected<meios::detail::unpacked_kind, meios::operation_failure> kind = tree->at(inside.generic_string());
        if(!kind)
            return meios::unexpected<meios::operation_failure>(kind.error());
        if(*kind == meios::detail::unpacked_kind::missing)
            return std::optional<meios::resolved_asset>{};
        return std::optional{meios::resolved_asset{tree->root() / inside, tree->root(), inside}};
    }

    std::optional<meios::resolved_asset> locate(std::string_view package, std::string_view relative) const
    {
        meios::source_lookup_result found = try_locate(package, relative);
        return found ? std::move(*found) : std::nullopt;
    }

    std::optional<std::filesystem::path> path_of(std::string_view package, std::string_view relative) const
    {
        const std::optional<meios::resolved_asset> found = locate(package, relative);
        return found ? std::optional{found->path()} : std::nullopt;
    }

    bool answers(std::string_view package, std::string_view relative) const
    {
        return locate(package, relative).has_value();
    }
};

inline std::filesystem::path unpacked_root(const include_tree::tree &held)
{
    return std::filesystem::canonical(held.root()) / "unpacked";
}

inline indexed_layer layer(const include_tree::tree &held, std::vector<entry> entries, std::vector<std::string> torn = {})
{
    return {std::make_unique<listed_tree>(unpacked_root(held), std::move(entries), std::move(torn))};
}

}

template<>
struct meios::detail::layer_traits<unpacked_layer_fixture::indexed_layer>
{
    static layer_statement statement(const unpacked_layer_fixture::indexed_layer &layer)
    {
        return {{layer.tree->root()}, {layer.tree->root()}};
    }

    static std::optional<std::reference_wrapper<unpacked_tree>> unpacked(const unpacked_layer_fixture::indexed_layer &layer)
    {
        return *layer.tree;
    }
};

#endif
