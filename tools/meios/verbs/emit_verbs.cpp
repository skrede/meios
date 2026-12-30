#include "verbs.h"
#include "arg_overrides.h"
#include "register_scanners.h"
#include "deferred_error_sink.h"

#include "meios/urdf/load.h"

#include "meios/bundle/flatten.h"
#include "meios/bundle/manifest.h"
#include "meios/bundle/package_writer.h"
#include "meios/bundle/scanner_registry.h"

#include "meios/diagnostic/level.h"
#include "meios/diagnostic/log_sink.h"

#include <string>
#include <filesystem>

namespace meios::cli
{

bool reported(const expected<load_result, load_error> &loaded, const deferred_error_sink &sink, log_sink &out)
{
    if(!loaded)
    {
        relay_failure(loaded.error(), out);
        return true;
    }
    if(sink.errors() == 0)
        return false;
    sink.replay_first(out);
    return true;
}

namespace
{

// A non-zero answer with no error counted would fail without saying why, so it names its cause.
int refused(verb_io &io, const std::string &cause)
{
    if(io.errors == 0)
        io.log.log(level::error, cause);
    return 1;
}

// The sources log into the deferral, so an error one of them reports while bundling is withheld until here; the load
// returned already on any error before it, so the first one withheld is this step's.
asset_manifest bundled(const load_result &loaded, source_stack &sources, const folder_request &request, emit_result &out, const deferred_error_sink &sink, verb_io &io)
{
    scanner_registry registry;
    register_scanners(registry);
    asset_manifest manifest = bundle_to_folder(loaded.robot, sources, registry, request, out, io.log);
    sink.replay_first(io.log);
    return manifest;
}

int verdict(const emit_result &out, const asset_manifest &manifest, verb_io &io)
{
    if(out.status != emit_status::ok)
        return refused(io, "could not close over the assets the model references: " + std::string(to_string(out.status)));
    if(!manifest.unresolved.empty())
        return refused(io, "could not resolve " + std::to_string(manifest.unresolved.size()) + " of the assets the model references");
    return 0;
}

}

int run_flatten(const verb_context &ctx, verb_io &io)
{
    deferred_error_sink sink(io.log);
    counting_sink arriving(sink, io.errors);
    capturing_log_sink capture(arriving);
    urdf_load_options opts;
    opts.package_roots = to_paths(ctx.package_paths);
    opts.eval          = eval_policy_of(ctx);
    if(!collect_arg_overrides(ctx.arg_overrides, opts.args, io.log) || !select_backend(ctx, opts, io.log))
        return 1;
    source_stack sources                           = build_sources(opts.package_roots, capture);
    const expected<load_result, load_error> loaded = load_urdf(positional(ctx, 0), opts, sources, capture);
    if(reported(loaded, sink, io.log))
        return 1;
    const emit_result result = flatten(loaded->robot, io.out, io.log);
    return result.status == emit_status::ok ? 0 : refused(io, "could not write the flattened document: " + std::string(to_string(result.status)));
}

int run_bundle(const verb_context &ctx, verb_io &io)
{
    deferred_error_sink sink(io.log);
    counting_sink arriving(sink, io.errors);
    capturing_log_sink capture(arriving);
    const auto name = ctx.value_flags.find("--name");
    if(name == ctx.value_flags.end() || name->second.empty())
    {
        io.log.log(level::error, "bundle requires --name");
        return 1;
    }
    urdf_load_options opts;
    opts.package_roots                             = to_paths(ctx.package_paths);
    source_stack sources                           = build_sources(opts.package_roots, capture);
    const expected<load_result, load_error> loaded = load_urdf(positional(ctx, 0), opts, sources, capture);
    if(reported(loaded, sink, io.log))
        return 1;
    emit_result out{};
    const folder_request request{std::filesystem::current_path() / name->second, name->second, collision_options{false}, false};
    const asset_manifest manifest = bundled(*loaded, sources, request, out, sink, io);
    return verdict(out, manifest, io);
}

int run_deps(const verb_context &ctx, verb_io &io)
{
    deferred_error_sink sink(io.log);
    counting_sink arriving(sink, io.errors);
    capturing_log_sink capture(arriving);
    urdf_load_options opts;
    opts.package_roots = to_paths(ctx.package_paths);
    opts.eval          = eval_policy_of(ctx);
    if(!collect_arg_overrides(ctx.arg_overrides, opts.args, io.log) || !select_backend(ctx, opts, io.log))
        return 1;
    source_stack sources                           = build_sources(opts.package_roots, capture);
    const expected<load_result, load_error> loaded = load_urdf(positional(ctx, 0), opts, sources, capture);
    if(reported(loaded, sink, io.log))
        return 1;
    emit_result out{};
    const folder_request request{std::filesystem::current_path(), std::filesystem::path(positional(ctx, 0)).stem().string(), collision_options{false}, true};
    const asset_manifest manifest = bundled(*loaded, sources, request, out, sink, io);
    for(const bundle_entry &entry : manifest.entries)
        io.out << entry.copy_source.string() << '\n';
    return verdict(out, manifest, io);
}

}
