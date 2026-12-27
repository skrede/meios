#ifndef HPP_GUARD_MEIOS_SOURCE_ZIP_ZIP_SOURCE_H
#define HPP_GUARD_MEIOS_SOURCE_ZIP_ZIP_SOURCE_H

#include "meios/source_zip/zip_input.h"
#include "meios/source_zip/zip_layout.h"
#include "meios/source_zip/zip_options.h"

#include "meios/io/source_lookup.h"
#include "meios/io/package_source.h"
#include "meios/io/resolved_asset.h"

#include "meios/diagnostic/log_sink.h"

#include <memory>
#include <string>
#include <vector>
#include <optional>
#include <filesystem>
#include <string_view>

namespace meios
{

namespace detail
{

class zip_state;

}

// Serves the packages of a zip archive as files of a scratch directory, which it removes with itself, so a path it hands
// out is readable until then. The first lookup into a package unpacks the whole of it. A name is found by its exact
// bytes, on a disk that folds case too. An archive that cannot be opened is reported once, at construction, and then
// fails every lookup.
class zip_source
{
public:
    zip_source(zip_input input, zip_layout layout, log_sink &log);
    zip_source(zip_input input, zip_layout layout, const zip_options &options, log_sink &log);

    zip_source(zip_source &&) noexcept;
    zip_source &operator=(zip_source &&) noexcept;
    zip_source(const zip_source &)            = delete;
    zip_source &operator=(const zip_source &) = delete;

    ~zip_source();

    bool opened() const;

    static capability_descriptor capabilities();

    std::optional<resolved_asset> locate(std::string_view package, std::string_view relative);

    source_lookup_result try_locate(std::string_view package, std::string_view relative);

    bool answers(std::string_view package, std::string_view relative) const;

    std::optional<std::filesystem::path> path_of(std::string_view package, std::string_view relative) const;

    std::vector<std::string> packages() const;

private:
    std::unique_ptr<detail::zip_state> m_state;

    friend struct detail::layer_traits<zip_source>;
};

namespace detail
{

template<>
struct layer_traits<zip_source>
{
    static layer_statement statement(const zip_source &source);

    static held_tree unpacked(const zip_source &source);

    static std::optional<blamed_failure> blamed(const zip_source &source);
};

}

}

#endif
