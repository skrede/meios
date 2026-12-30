#include "load_sniff.h"
#include "load_stage.h"
#include "load_acquire.h"
#include "load_display.h"
#include "yaml_resource.h"

#include "meios/io/text_reader_operations.h"

#include "meios/urdf/load.h"
#include "meios/urdf/urdf_reader.h"
#include "meios/urdf/parse_context.h"

#include "meios/sink/world_recorder.h"

#include "meios/io/source_stack.h"

#include "meios/xacro/budget.h"
#include "meios/xacro/eval_scope.h"
#include "meios/xacro/structural.h"
#include "meios/xacro/core_evaluator.h"
#include "meios/xacro/expand_document.h"
#include "meios/xacro/evaluator_limits.h"
#include "meios/xacro/yaml_parser_handle.h"
#include "meios/xacro/text_resource_loader.h"

#include "meios/detail/writing_file.h"
#include "meios/detail/asset_origins.h"

#include "meios/diagnostic/claims.h"
#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/expansion_error.h"
#include "meios/diagnostic/diagnostic_code.h"
#include "meios/diagnostic/source_location.h"
#include "meios/diagnostic/capturing_log_sink.h"

#include <map>
#include <string>
#include <vector>
#include <utility>
#include <optional>
#include <filesystem>
#include <functional>
#include <string_view>

namespace meios::detail
{

namespace
{

void seed_caller_args(eval_scope &scope, const std::map<std::string, std::string> &args)
{
    for(const std::pair<const std::string, std::string> &arg : args)
        scope.arguments().set(arg.first, value{strip_authored_markers(arg.second)});
}

std::optional<expansion_error> drive(std::string_view text, const writing_file &document, bool expandable, const urdf_load_options &opts, parse_context &ctx, world_recorder &recorder)
{
    basic_parser<urdf_reader> parser(ctx);
    if(!expandable)
    {
        parser.parse(text, recorder);
        return std::nullopt;
    }
    eval_scope scope;
    seed_caller_args(scope, opts.args);
    // The loader's bound is the evaluator's own byte ceiling: the read is where an auxiliary
    // document is allocated, and the parser's cumulative charge only runs once it is already held.
    scope.install_text_loader(make_yaml_text_loader(ctx.sources, opts.package_roots, ctx.log, evaluator_limits{}.bytes, opts.includes, document.named));
    scope.install_yaml_parser(opts.yaml);
    expected<document_expansion, expansion_error> expanded =
            expand_document(text, scope, ctx.sources, document, expansion_limits{}, opts.eval, opts.backend, ctx.log, opts.includes, opts.package_roots);
    if(!expanded)
        return shown_error(std::move(expanded.error()), ctx.sources);
    ctx.origins->get() = std::move(expanded->origins);
    parser.parse(expanded->expanded.document, recorder);
    return std::nullopt;
}

unexpected<load_error> make_error(source_location loc, std::string message, diagnostic_code code, std::vector<captured_diagnostic> records,
                                  std::optional<operation_failure> cause = std::nullopt)
{
    return unexpected<load_error>(load_error{std::move(loc), std::move(message), code, std::move(records), cause});
}

expected<load_result, load_error> assemble(world_recorder &recorder, capture_window &window, const std::filesystem::path &path, completeness withheld)
{
    std::vector<captured_diagnostic> records = anchored(window.records(), path);
    if(window.errors() > 0)
    {
        const captured_diagnostic first = *window.first();
        source_location loc             = first.loc.file.empty() ? source_location{path, 0, 0} : first.loc;
        return make_error(std::move(loc), first.message, first.code, std::move(records), first.cause);
    }
    const completeness claims = claims_from(records) & ~withheld;
    return load_result{recorder.take_model(), std::move(records), claims};
}

class null_stage_probe final : public load_stage_probe
{
public:
    void entered(load_stage_point) override
    {
    }
};

}

std::vector<captured_diagnostic> anchored(std::vector<captured_diagnostic> records, const std::filesystem::path &path)
{
    for(captured_diagnostic &record : records)
        if(record.loc.file.empty())
            record.loc.file = path;
    return records;
}

expected<load_result, load_error> drive_text(std::string_view text, const writing_file &document, const urdf_load_options &opts, source_stack &sources, capture_window &window,
                                             log_sink &log, load_stage_probe &probe)
{
    const std::filesystem::path &path = document.named;
    probe.entered(load_stage_point::sniff);
    const sniff_result sniff = sniff_robot(text, path);
    if(sniff.error)
        return make_error(sniff.error->loc, sniff.error->message, sniff.error->code, anchored(window.records(), path));

    world_recorder recorder(log, opts.topology);
    core_evaluator eval;
    asset_origins origins(document);
    parse_context ctx{sources, eval, log, opts.on_missing, opts.topology, opts.materials, opts.strict, path, completeness::none, opts.package_roots, opts.includes, std::ref(origins)};
    probe.entered(load_stage_point::drive);
    const std::optional<expansion_error> refused = drive(text, document, sniff.expandable, opts, ctx, recorder);
    probe.entered(load_stage_point::assemble);
    if(refused)
        return make_error(refused->loc, refused->message, refused->code, anchored(window.records(), path), refused->cause);
    return assemble(recorder, window, path, ctx.withheld);
}

expected<load_result, load_error> drive_text(std::string_view text, const writing_file &document, const urdf_load_options &opts, source_stack &sources, capture_window &window,
                                             log_sink &log)
{
    null_stage_probe probe;
    return drive_text(text, document, opts, sources, window, log, probe);
}

expected<load_result, load_error> drive_load(const std::filesystem::path &path, const urdf_load_options &opts, source_stack &sources, capture_window &window, log_sink &log,
                                             const text_reader_operations &operations, load_stage_probe &probe)
{
    expected<std::string, load_error> text = acquire_load_text(path, window, operations);
    if(!text)
        return unexpected<load_error>(std::move(text.error()));
    return drive_text(*text, writing_file{path, std::nullopt}, opts, sources, window, log, probe);
}

expected<load_result, load_error> drive_load(const std::filesystem::path &path, const urdf_load_options &opts, source_stack &sources, capture_window &window, log_sink &log)
{
    null_stage_probe probe;
    return drive_load(path, opts, sources, window, log, default_text_reader_operations(), probe);
}

}
