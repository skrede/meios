#ifndef HPP_GUARD_MEIOS_IO_SOURCE_HANDLE_H
#define HPP_GUARD_MEIOS_IO_SOURCE_HANDLE_H

#include "meios/io/package_source.h"
#include "meios/io/source_lookup.h"
#include "meios/io/resolved_asset.h"
#include "meios/io/source_erasure.h"

#include <string>
#include <memory>
#include <vector>
#include <cassert>
#include <utility>
#include <optional>
#include <filesystem>
#include <string_view>

namespace meios
{

// The optional capabilities resolve here through if constexpr, so a bytes-only source needs no virtual to opt out.
class source_handle
{
public:
    template<package_source S>
    explicit source_handle(S s)
            : m_self(std::make_unique<detail::source_model<S>>(std::move(s)))
    {
    }

    source_handle(source_handle &&) noexcept            = default;
    source_handle &operator=(source_handle &&) noexcept = default;
    source_handle(const source_handle &)                = delete;
    source_handle &operator=(const source_handle &)     = delete;

    ~source_handle() = default;

    // A moved-from handle is empty; every dispatch member asserts valid().
    bool valid() const noexcept
    {
        return m_self != nullptr;
    }

    capability_descriptor capabilities() const
    {
        assert(valid() && "capabilities() on a moved-from source_handle");
        return m_self->do_caps();
    }

    std::optional<resolved_asset> locate(std::string_view pkg, std::string_view rel)
    {
        assert(valid() && "locate() on a moved-from source_handle");
        return m_self->do_locate(pkg, rel);
    }

    source_lookup_result try_locate(std::string_view pkg, std::string_view rel)
    {
        assert(valid() && "try_locate() on a moved-from source_handle");
        return m_self->do_try_locate(pkg, rel);
    }

    std::optional<std::filesystem::path> path_of(std::string_view pkg, std::string_view rel) const
    {
        assert(valid() && "path_of() on a moved-from source_handle");
        return m_self->do_path(pkg, rel);
    }

    // Non-const because a source without answers is asked through its non-const locate.
    bool answers(std::string_view pkg, std::string_view rel)
    {
        assert(valid() && "answers() on a moved-from source_handle");
        return m_self->do_answers(pkg, rel);
    }

    // Answered from the source's type alone; the source is asked nothing.
    bool names_paths() const
    {
        assert(valid() && "names_paths() on a moved-from source_handle");
        return m_self->do_names_paths();
    }

    std::vector<std::string> packages() const
    {
        assert(valid() && "packages() on a moved-from source_handle");
        return m_self->do_enumerate();
    }

private:
    std::unique_ptr<detail::erased_source> m_self;

    // Hidden friends, reached only by argument-dependent lookup, for the library's own layer questions.
    friend detail::layer_statement statement_of(const source_handle &layer)
    {
        assert(layer.valid() && "statement_of() on a moved-from source_handle");
        return layer.m_self->do_statement();
    }

    // Answered from the source's type alone, as names_paths is. The typed lookup of any other source is its locate again.
    friend bool fails_typed(const source_handle &layer)
    {
        assert(layer.valid() && "fails_typed() on a moved-from source_handle");
        return layer.m_self->do_fails_typed();
    }

    friend detail::held_tree unpacked_by(const source_handle &layer)
    {
        assert(layer.valid() && "unpacked_by() on a moved-from source_handle");
        return layer.m_self->do_unpacked();
    }

    friend std::optional<detail::blamed_failure> blamed_by(const source_handle &layer)
    {
        assert(layer.valid() && "blamed_by() on a moved-from source_handle");
        return layer.m_self->do_blamed();
    }
};

}

#endif
