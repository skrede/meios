#ifndef HPP_GUARD_MEIOS_XACRO_TEXT_RESOURCE_LOADER_H
#define HPP_GUARD_MEIOS_XACRO_TEXT_RESOURCE_LOADER_H

#include "meios/expected.h"

#include <memory>
#include <string>
#include <utility>
#include <filesystem>
#include <string_view>

namespace meios
{

// A fetcher returns a crossed read ceiling unlogged, since only the evaluator can make it one located terminal record, and logs every other failure
// itself. The built-in evaluator reports a containment refusal at its location under uncontained_asset, any other unread document under unresolved_asset.
enum class text_resource_failure
{
    uncontained,
    unreachable,
    exhausted
};

using text_resource_result = expected<std::string, text_resource_failure>;

// std::move_only_function is C++23 and a copyable callable cannot own a move-only implementor, hence the unique_ptr
// behind a vtable. The document is per call: a relative spec belongs to the file it is written in.
class text_resource_loader
{
public:
    struct fetcher
    {
        fetcher()                           = default;
        fetcher(const fetcher &)            = default;
        fetcher &operator=(const fetcher &) = default;
        fetcher(fetcher &&)                 = default;
        fetcher &operator=(fetcher &&)      = default;
        virtual ~fetcher()                  = default;

        virtual text_resource_result fetch(std::string_view spec, const std::filesystem::path &document) = 0;
    };

    text_resource_loader() = default;
    explicit text_resource_loader(std::unique_ptr<fetcher> impl)
            : m_impl(std::move(impl))
    {
    }

    text_resource_loader(text_resource_loader &&) noexcept            = default;
    text_resource_loader &operator=(text_resource_loader &&) noexcept = default;
    text_resource_loader(const text_resource_loader &)                = delete;
    text_resource_loader &operator=(const text_resource_loader &)     = delete;

    ~text_resource_loader() = default;

    bool valid() const noexcept
    {
        return m_impl != nullptr;
    }

    text_resource_result operator()(std::string_view spec, const std::filesystem::path &document) const
    {
        return m_impl->fetch(spec, document);
    }

private:
    std::unique_ptr<fetcher> m_impl;
};

}

#endif
