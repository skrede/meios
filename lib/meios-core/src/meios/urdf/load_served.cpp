#include "load_stage.h"
#include "load_display.h"

#include "meios/urdf/load.h"

#include "meios/io/text_reader.h"
#include "meios/io/path_grammar.h"
#include "meios/io/source_stack.h"
#include "meios/io/served_reference.h"
#include "meios/io/unpacked_display.h"

#include "meios/xacro/served_lookup.h"
#include "meios/xacro/include_locate.h"
#include "meios/xacro/include_target.h"

#include "meios/detail/read_located.h"
#include "meios/detail/writing_file.h"

#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/diagnostic_code.h"
#include "meios/diagnostic/source_location.h"
#include "meios/diagnostic/operation_failure.h"
#include "meios/diagnostic/capturing_log_sink.h"
#include "meios/diagnostic/captured_diagnostic.h"

#include <string>
#include <vector>
#include <utility>
#include <optional>
#include <string_view>

namespace meios::detail
{

namespace
{

struct fault
{
    diagnostic_code code;
    std::string message;
    std::optional<operation_failure> cause;
};

struct served_text
{
    writing_file document;
    std::string text;
};

std::string spelled(const served_reference &document)
{
    return document.package + '/' + document.relative;
}

fault malformed(const served_reference &document, std::string_view why)
{
    return {diagnostic_code::malformed_asset_uri, "malformed served reference '" + spelled(document) + "': " + std::string(why), std::nullopt};
}

// The rules a package:// reference has, judged before any layer is asked.
std::optional<fault> misnamed(const served_reference &document)
{
    if(document.package.empty())
        return malformed(document, "it names no package");
    if(const std::string_view why = package_name_fault(document.package); !why.empty())
        return malformed(document, "a package is named by its name alone, and " + std::string(why));
    if(document.relative.empty())
        return malformed(document, "it names no file in the package");
    if(rooted(document.relative))
        return malformed(document, "its path is not relative to the package");
    return std::nullopt;
}

fault uncontained(const served_reference &document, std::string_view why)
{
    return {diagnostic_code::uncontained_asset, "document '" + spelled(document) + "' " + std::string(why), std::nullopt};
}

fault unopened(const served_reference &document, const std::string &why, std::optional<operation_failure> cause)
{
    return {diagnostic_code::cannot_open, "cannot open document '" + spelled(document) + "': " + why, std::move(cause)};
}

fault failed_lookup(const served_reference &document, const operation_failure &cause)
{
    if(cause.operation == operation_kind::contain)
        return uncontained(document, "leads out of every directory its source admits");
    return unopened(document, std::string(to_string(cause.operation)) + " failed: " + cause.native.message(), cause);
}

// A layer naming paths resolves each `..` through links, so a record of the folded path could name another file.
writing_file writer_from(const served_hit &hit, const served_reference &document, std::string normalized, source_stack &sources)
{
    served_document record{hit.layer, document.package, std::move(normalized)};
    const bool keeps_record = spelled_without_parent(document.relative) || serves_bytes(sources, record);
    return {hit.asset.named().value_or(hit.asset.path()), keeps_record ? std::optional{std::move(record)} : std::nullopt};
}

expected<served_text, fault> acquire(const served_reference &document, source_stack &sources, log_sink &log)
{
    if(std::optional<fault> wrong = misnamed(document))
        return unexpected<fault>(std::move(*wrong));
    bool escaped           = false;
    std::string normalized = normalize_relative(document.relative, escaped);
    if(escaped)
        return unexpected<fault>(uncontained(document, "leaves its package"));
    const served_lookup found = try_locate_served(sources, document.package, document.relative, source_location{spelled(document), 0, 0}, log);
    if(!found)
        return unexpected<fault>(failed_lookup(document, found.error()));
    if(!*found)
        return unexpected<fault>(unopened(document, "no source layer answers it", std::nullopt));
    text_read_result text = read_located((*found)->asset);
    if(!text && text.error().kind == text_read_failure_kind::uncontained)
        return unexpected<fault>(uncontained(document, "could not be read: " + read_failure_reason(text.error())));
    if(!text)
        return unexpected<fault>(unopened(document, read_failure_reason(text.error()), text.error().cause));
    return served_text{writer_from(**found, document, std::move(normalized), sources), std::move(*text)};
}

// The refusal is recorded in the error alone, as for a path that cannot be read: a caller that relays it would otherwise
// print it twice.
unexpected<load_error> refuse(const served_reference &document, const fault &why, const source_stack &sources, const capture_window &window)
{
    const source_location loc{spelled(document), 0, 0};
    std::vector<captured_diagnostic> records = anchored(window.records(), loc.file);
    const std::string message                = shown_names(sources).text(why.message, why.cause);
    records.push_back({why.code, loc, message, why.cause});
    return unexpected<load_error>({loc, message, why.code, std::move(records), why.cause});
}

}

}

namespace meios
{

expected<load_result, load_error> load_urdf(const served_reference &document, const urdf_load_options &opts, source_stack &sources, capturing_log_sink &log)
{
    capture_window window(log);
    detail::showing_log_sink showing(sources, window.log());
    const expected<detail::served_text, detail::fault> acquired = detail::acquire(document, sources, showing);
    if(!acquired)
        return detail::shown_outcome(detail::refuse(document, acquired.error(), sources, window), sources);
    return detail::shown_outcome(detail::drive_text(acquired->text, acquired->document, opts, sources, window, showing), sources);
}

}
