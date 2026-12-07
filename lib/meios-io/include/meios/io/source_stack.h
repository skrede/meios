#ifndef HPP_GUARD_MEIOS_IO_SOURCE_STACK_H
#define HPP_GUARD_MEIOS_IO_SOURCE_STACK_H

#include "meios/io/source_handle.h"
#include "meios/io/source_lookup.h"

#include "meios/diagnostic/level.h"
#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/operation_failure.h"

#include <span>
#include <string>
#include <vector>
#include <cstddef>
#include <utility>
#include <optional>
#include <string_view>

namespace meios
{

// Index 0 has the highest precedence; a lower layer that could also answer is reported as an info shadow diagnostic. A
// layer modeling answers is asked through it alone, so its refusal cannot fail a lookup a higher layer answered; any
// other through locate, with whatever that logs or writes. Either lookup ends at a layer's containment refusal, so no
// lower layer's copy of a file it refused is read; the logging lookup asks a layer's typed lookup first and its logging
// lookup only after a failure, so the layer logs its own record of it.
class source_stack
{
public:
    template<package_source... Ss>
    explicit source_stack(Ss... sources)
            : m_layers()
    {
        m_layers.reserve(sizeof...(Ss));
        (m_layers.emplace_back(source_handle(std::move(sources))), ...);
    }

    source_stack &push_back(source_handle handle)
    {
        m_layers.push_back(std::move(handle));
        return *this;
    }

    std::span<source_handle> layers() noexcept
    {
        return m_layers;
    }

    std::span<const source_handle> layers() const noexcept
    {
        return m_layers;
    }

    std::size_t size() const noexcept
    {
        return m_layers.size();
    }

    bool empty() const noexcept
    {
        return m_layers.empty();
    }

    std::optional<resolved_asset> locate(std::string_view pkg, std::string_view rel, log_sink &log)
    {
        std::optional<resolved_asset> hit;
        bool refused     = false;
        std::size_t rank = 0;
        for(; rank < m_layers.size() && !hit && !refused; ++rank)
            hit = ask(m_layers[rank], pkg, rel, refused);
        note_shadows(pkg, rel, rank, log);
        return hit;
    }

    source_lookup_result try_locate(std::string_view pkg, std::string_view rel, log_sink &log)
    {
        std::optional<resolved_asset> hit;
        std::optional<operation_failure> failure;
        std::size_t rank = 0;
        for(; rank < m_layers.size() && !hit && !refused(failure); ++rank)
            consider(m_layers[rank].try_locate(pkg, rel), hit, failure);
        note_shadows(pkg, rel, rank, log);
        if(hit)
            return hit;
        if(failure)
            return unexpected<operation_failure>(*failure);
        return std::optional<resolved_asset>{};
    }

    void note_shadows(std::string_view pkg, std::string_view rel, std::size_t from, log_sink &log)
    {
        for(std::size_t rank = from; rank < m_layers.size(); ++rank)
            if(m_layers[rank].answers(pkg, rel))
                log.log(level::info, shadow_message(pkg, rel, rank));
    }

private:
    std::vector<source_handle> m_layers;

    static bool refused(const std::optional<operation_failure> &failure)
    {
        return failure && failure->operation == operation_kind::contain;
    }

    static std::optional<resolved_asset> ask(source_handle &layer, std::string_view pkg, std::string_view rel, bool &refused)
    {
        source_lookup_result found = layer.try_locate(pkg, rel);
        if(found)
            return std::move(*found);
        refused = found.error().operation == operation_kind::contain;
        return layer.locate(pkg, rel);
    }

    static void consider(source_lookup_result found, std::optional<resolved_asset> &hit, std::optional<operation_failure> &failure)
    {
        if(!found)
        {
            if(!failure || found.error().operation == operation_kind::contain)
                failure = found.error();
            return;
        }
        if(!*found)
            return;
        hit = std::move(*found);
        failure.reset();
    }

    static std::string shadow_message(std::string_view pkg, std::string_view rel, std::size_t rank)
    {
        return "package path \"" + std::string(pkg) + '/' + std::string(rel) + "\" also resolved by lower-precedence layer " + std::to_string(rank) +
                "; shadowed by a higher-precedence source";
    }
};

}

#endif
