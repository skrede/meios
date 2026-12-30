#include "verbs.h"
#include "validate_sdf.h"

#include "meios/sdf/load.h"

#include "meios/load/load_result.h"

#include "meios/io/source_stack.h"

#include "meios/diagnostic/level.h"
#include "meios/diagnostic/claims.h"
#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/load_error.h"
#include "meios/diagnostic/strictness.h"
#include "meios/diagnostic/completeness.h"
#include "meios/diagnostic/missing_asset.h"
#include "meios/diagnostic/diagnostic_code.h"
#include "meios/diagnostic/source_location.h"
#include "meios/diagnostic/captured_diagnostic.h"
#include "meios/diagnostic/capturing_log_sink.h"

#include "meios/expected.h"

#include <string>
#include <algorithm>

namespace meios::cli
{

namespace
{

class classing_sink final : public log_sink
{
public:
    using log_sink::log;

    classing_sink()
            : m_malformed()
            , m_connectivity()
    {
    }

    void log(level lvl, const std::string &message) override
    {
        m_malformed.log(lvl, message);
    }

    void log(level lvl, const source_location &location, const std::string &message) override
    {
        m_malformed.log(lvl, location, message);
    }

    void log(level lvl, diagnostic_code code, const source_location &location, const std::string &message) override
    {
        recording_sink &found = cleared_by(code) == completeness::topology_valid ? m_connectivity : m_malformed;
        found.log(lvl, location, message);
    }

    validation_report report() const
    {
        validation_report found;
        if(m_malformed.had_error())
            add_finding(found, 1, "malformed", m_malformed.messages());
        if(m_connectivity.had_error())
            add_finding(found, 2, "connectivity", m_connectivity.messages());
        return found;
    }

private:
    recording_sink m_malformed;
    recording_sink m_connectivity;
};

bool recorded(const capturing_log_sink &capture, const load_error &error)
{
    return std::ranges::any_of(capture.records(), [&error](const captured_diagnostic &one) { return one.code == error.code && one.message == error.message; });
}

}

validation_report classify_sdf(const std::filesystem::path &path, const std::vector<std::filesystem::path> &roots)
{
    sdf_load_options opts;
    opts.on_missing    = missing_asset::warn;
    opts.strict        = strictness::fail;
    opts.package_roots = roots;

    classing_sink classes;
    capturing_log_sink capture(classes);
    source_stack sources                           = build_sources(roots, capture);
    const expected<load_result, load_error> loaded = load_sdf(path, opts, sources, capture);
    // A file that cannot be read is told by the error alone, and by no record.
    if(!loaded && !recorded(capture, loaded.error()))
        classes.log(level::error, loaded.error().code, loaded.error().loc, loaded.error().message);
    return classes.report();
}

}
