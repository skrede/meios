#include "verbs.h"
#include "validate.h"
#include "validate_sdf.h"
#include "document_format.h"

#include "meios/urdf/load.h"
#include "meios/urdf/yaml_resource.h"

#include "meios/model/topology.h"

#include "meios/bundle/asset_bytes.h"

#include "meios/detail/document_text.h"

#include "meios/xacro/budget.h"
#include "meios/xacro/eval_scope.h"
#include "meios/xacro/structural.h"
#include "meios/xacro/eval_policy.h"
#include "meios/xacro/include_options.h"
#include "meios/xacro/evaluator_limits.h"

#include "meios/io/source_stack.h"
#include "meios/io/text_reader.h"

#include "meios/diagnostic/level.h"
#include "meios/diagnostic/diagnostic_code.h"
#include "meios/diagnostic/source_location.h"
#include "meios/diagnostic/capturing_log_sink.h"

#include <string>
#include <vector>
#include <utility>
#include <optional>
#include <algorithm>
#include <string_view>

namespace meios::cli
{

void recording_sink::log(level lvl, const std::string &message)
{
    if(lvl == level::error)
        m_messages.push_back(message);
}

void recording_sink::log(level lvl, const source_location &location, const std::string &message)
{
    if(lvl == level::error)
        m_messages.push_back(to_string(location) + ": " + message);
}

int exit_code(const validation_report &report)
{
    int code = 0;
    for(const validation_finding &finding : report.findings)
        if(code == 0 || finding.code < code)
            code = finding.code;
    return code;
}

void add_finding(validation_report &report, int code, std::string klass, std::vector<std::string> messages)
{
    report.findings.push_back(validation_finding{ code, std::move(klass), std::move(messages) });
    std::sort(report.findings.begin(), report.findings.end(),
              [](const validation_finding &a, const validation_finding &b) { return a.code < b.code; });
}

namespace
{

// Reads the namespace declaration, never a diagnostic, so class attribution stays a function of which pass
// raised an error.
bool declares_xacro(std::string_view bytes)
{
    return bytes.find("xmlns:xacro") != std::string_view::npos;
}

urdf_load_options probe_options(const std::vector<std::filesystem::path> &roots)
{
    urdf_load_options opts;
    opts.topology = topology_policy::skip;
    opts.materials = material_policy::skip;
    opts.on_missing = missing_asset::warn;
    opts.strict = strictness::fail;
    opts.package_roots = roots;
    return opts;
}

bool xacro_expands(std::string_view bytes, const std::filesystem::path &path,
                   const std::vector<std::filesystem::path> &roots, recording_sink &sink)
{
    const include_options includes;
    capturing_log_sink capture(sink);
    source_stack sources = build_sources(roots, capture);
    eval_scope scope;
    scope.install_text_loader(detail::make_yaml_text_loader(sources, roots, capture, evaluator_limits{}.bytes, includes, path));
    scope.install_yaml_parser(probe_options(roots).yaml);
    const expected<expansion, expansion_error> expanded =
        expand(bytes, scope, sources, path, expansion_limits{}, eval_policy::fail, {}, capture, includes, roots);
    return expanded.has_value();
}

model<double> probe_load(const std::filesystem::path &path,
                         const std::vector<std::filesystem::path> &roots, recording_sink &well_formed)
{
    capturing_log_sink capture(well_formed);
    source_stack sources = build_sources(roots, capture);
    const expected<load_result, load_error> loaded =
        load_urdf(path, probe_options(roots), sources, capture);
    if(loaded)
        return loaded->robot;
    if(!well_formed.had_error())
        well_formed.log(level::error, loaded.error().code, loaded.error().loc, loaded.error().message);
    return {};
}

// A document that cannot be read is a document that cannot be loaded, which is what class one
// already names, so the failure takes the well-formedness channel rather than a class of its own.
validation_report refused_read(const std::filesystem::path &path, const text_read_failure &failure,
                               recording_sink &well_formed)
{
    well_formed.log(level::error, diagnostic_code::cannot_open,
                    source_location{ path.string(), 0, 0 }, failure.cause,
                    "cannot read input file \"" + path.string() + "\": "
                        + detail::read_failure_reason(failure));
    validation_report report;
    add_finding(report, 1, "malformed", well_formed.messages());
    return report;
}

validation_report assemble_report(bool xacro, bool expand_ok, const topology_result &topo,
                                  recording_sink &well_formed, recording_sink &expansion,
                                  recording_sink &topology)
{
    validation_report report;
    // Class 1 covers a document, or an immediate asset reference, that cannot be loaded: the one sink records
    // both strictness errors and a source's containment rejection of a root-escaping reference.
    if(well_formed.had_error() && (!xacro || expand_ok))
        add_finding(report, 1, "malformed", well_formed.messages());
    if(xacro && !expand_ok)
        add_finding(report, 4, "unsupported-feature", expansion.messages());
    if(!topo.ok)
        add_finding(report, 2, "connectivity", topology.messages());
    return report;
}

}

validation_report classify(const std::filesystem::path &path,
                           const std::vector<std::filesystem::path> &roots)
{
    if(format_of(path) == document_format::sdf)
        return classify_sdf(path, roots);

    recording_sink well_formed;
    const text_read_result bytes = read_text_file(path);
    if(!bytes)
        return refused_read(path, bytes.error(), well_formed);

    recording_sink expansion;
    recording_sink topology;
    const model<double> robot = probe_load(path, roots, well_formed);
    const std::optional<std::string> converted = detail::converted_document(*bytes);
    const bool xacro = declares_xacro(converted ? *converted : *bytes);
    const bool expand_ok = xacro ? xacro_expands(*bytes, path, roots, expansion) : true;
    capturing_log_sink capture(topology);
    const topology_result topo =
        reconstruct_topology(robot.links, robot.joints, capture, topology_policy::fail);

    return assemble_report(xacro, expand_ok, topo, well_formed, expansion, topology);
}

}
