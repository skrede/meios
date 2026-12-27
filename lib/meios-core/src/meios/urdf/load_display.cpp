#include "load_display.h"

#include "meios/io/source_stack.h"
#include "meios/io/unpacked_display.h"

#include "meios/diagnostic/captured_diagnostic.h"

#include <utility>

namespace meios::detail
{

namespace
{

template<typename Report>
void show(Report &report, const shown_names &names)
{
    report.loc     = names.location(report.loc);
    report.message = names.text(std::move(report.message));
}

}

expected<load_result, load_error> shown_outcome(expected<load_result, load_error> outcome, const source_stack &sources)
{
    const shown_names names(sources);
    if(names.empty())
        return outcome;
    for(captured_diagnostic &record : outcome ? outcome->diagnostics : outcome.error().diagnostics)
        show(record, names);
    if(!outcome)
        show(outcome.error(), names);
    return outcome;
}

expansion_error shown_error(expansion_error error, const source_stack &sources)
{
    const shown_names names(sources);
    error.message = names.text(std::move(error.message), error.cause);
    show(error, names);
    return error;
}

}
