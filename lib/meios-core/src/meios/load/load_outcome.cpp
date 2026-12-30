#include "load_outcome.h"

#include "meios/io/source_handle.h"
#include "meios/io/directory_source.h"

#include "meios/diagnostic/claims.h"

#include <utility>

namespace meios::detail
{

source_stack sources_of(const std::vector<std::filesystem::path> &roots, log_sink &log)
{
    source_stack sources;
    for(const std::filesystem::path &root : roots)
        sources.push_back(source_handle(directory_source(root, log)));
    return sources;
}

std::vector<captured_diagnostic> anchored(std::vector<captured_diagnostic> records, const std::filesystem::path &path)
{
    for(captured_diagnostic &record : records)
        if(record.loc.file.empty())
            record.loc.file = path;
    return records;
}

unexpected<load_error> failed_load(source_location loc, std::string message, diagnostic_code code, std::vector<captured_diagnostic> records,
                                   std::optional<operation_failure> cause)
{
    return unexpected<load_error>(load_error{std::move(loc), std::move(message), code, std::move(records), cause});
}

expected<load_result, load_error> assembled(world_recorder &recorder, capture_window &window, const std::filesystem::path &path, completeness withheld)
{
    std::vector<captured_diagnostic> records = anchored(window.records(), path);
    if(window.errors() > 0)
    {
        const captured_diagnostic first = *window.first();
        source_location loc             = first.loc.file.empty() ? source_location{path, 0, 0} : first.loc;
        return failed_load(std::move(loc), first.message, first.code, std::move(records), first.cause);
    }
    const completeness claims = claims_from(records) & ~withheld;
    return load_result{recorder.take_model(), std::move(records), claims};
}

}
