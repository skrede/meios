#ifndef HPP_GUARD_MEIOS_IO_SOURCE_ERASURE_H
#define HPP_GUARD_MEIOS_IO_SOURCE_ERASURE_H

#include "meios/io/source_lookup.h"
#include "meios/io/package_source.h"
#include "meios/io/resolved_asset.h"

#include <string>
#include <vector>
#include <utility>
#include <optional>
#include <filesystem>
#include <string_view>

namespace meios::detail
{

struct erased_source
{
    erased_source()                                 = default;
    erased_source(const erased_source &)            = default;
    erased_source &operator=(const erased_source &) = default;
    erased_source(erased_source &&)                 = default;
    erased_source &operator=(erased_source &&)      = default;
    virtual ~erased_source()                        = default;

    virtual capability_descriptor do_caps() const                                                  = 0;
    virtual std::optional<resolved_asset> do_locate(std::string_view, std::string_view)            = 0;
    virtual source_lookup_result do_try_locate(std::string_view, std::string_view)                 = 0;
    virtual std::optional<std::filesystem::path> do_path(std::string_view, std::string_view) const = 0;
    virtual bool do_answers(std::string_view, std::string_view)                                    = 0;
    virtual bool do_names_paths() const                                                            = 0;
    virtual bool do_fails_typed() const                                                            = 0;
    virtual std::vector<std::string> do_enumerate() const                                          = 0;
    virtual layer_statement do_statement() const                                                   = 0;
    virtual held_tree do_unpacked() const                                                          = 0;
    virtual std::optional<blamed_failure> do_blamed() const                                        = 0;
};

template<package_source S>
struct source_model final : erased_source
{
    explicit source_model(S s)
            : m_src(std::move(s))
    {
    }

    capability_descriptor do_caps() const override
    {
        return m_src.capabilities();
    }

    std::optional<resolved_asset> do_locate(std::string_view pkg, std::string_view rel) override
    {
        return m_src.locate(pkg, rel);
    }

    source_lookup_result do_try_locate(std::string_view pkg, std::string_view rel) override
    {
        if constexpr(provides_typed_lookup<S>)
            return m_src.try_locate(pkg, rel);
        else
            return m_src.locate(pkg, rel);
    }

    std::optional<std::filesystem::path> do_path(std::string_view pkg, std::string_view rel) const override
    {
        if constexpr(provides_path<S>)
        {
            return m_src.path_of(pkg, rel);
        }
        else
        {
            (void)pkg;
            (void)rel;
            return std::nullopt;
        }
    }

    bool do_answers(std::string_view pkg, std::string_view rel) override
    {
        if constexpr(answers_quietly<S>)
            return m_src.answers(pkg, rel);
        else
            return m_src.locate(pkg, rel).has_value();
    }

    bool do_names_paths() const override
    {
        return provides_path<S>;
    }

    bool do_fails_typed() const override
    {
        return provides_typed_lookup<S>;
    }

    std::vector<std::string> do_enumerate() const override
    {
        if constexpr(enumerates_packages<S>)
            return m_src.packages();
        else
            return {};
    }

    layer_statement do_statement() const override
    {
        if constexpr(states_itself<S>)
            return layer_traits<S>::statement(m_src);
        else
            return {};
    }

    held_tree do_unpacked() const override
    {
        if constexpr(unpacks_to_disk<S>)
            return layer_traits<S>::unpacked(m_src);
        else
            return std::nullopt;
    }

    std::optional<blamed_failure> do_blamed() const override
    {
        if constexpr(names_its_failure<S>)
            return layer_traits<S>::blamed(m_src);
        else
            return std::nullopt;
    }

    S m_src;
};

}

#endif
