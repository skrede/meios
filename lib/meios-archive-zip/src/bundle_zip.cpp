#include "meios/archive/zip_writer.h"

#include "meios/bundle/replay.h"
#include "meios/bundle/manifest.h"
#include "meios/bundle/urdf_writer.h"
#include "meios/bundle/packaged_model.h"
#include "meios/bundle/scanner_registry.h"

#include "meios/io/source_stack.h"
#include "meios/io/unpacked_display.h"

#include "meios/diagnostic/log_sink.h"

#include <map>
#include <string>
#include <memory>
#include <vector>
#include <sstream>
#include <utility>
#include <functional>

namespace meios
{

namespace
{

// The core's planner is internal to its translation unit, so it is duplicated here rather than shared.
class manifest_planner : public reference_planner::planner
{
public:
    manifest_planner(manifest_builder &builder, scanner_registry &registry)
        : m_builder(builder), m_registry(registry)
    {}

    std::map<std::string, std::string> plan(const std::vector<reference_record> &refs) override
    {
        for(const reference_record &ref : refs)
            m_builder.get().add_reference(ref);
        m_builder.get().close_over(m_registry.get());
        return m_builder.get().rewrites();
    }

private:
    std::reference_wrapper<manifest_builder> m_builder;
    std::reference_wrapper<scanner_registry> m_registry;
};

template <typename Robot>
asset_manifest bundle_impl(const Robot &robot, source_stack &sources, scanner_registry &registry,
                           const zip_request &request, emit_result &out, log_sink &log)
{
    detail::showing_log_sink showing(sources, log);
    manifest_builder builder(request.bundle_name, request.collisions, sources, log);
    reference_planner hook(std::make_unique<manifest_planner>(builder, registry));
    std::ostringstream buffer;
    urdf_writer writer(buffer, showing, request.bundle_name, std::move(hook));
    replay(robot, writer, showing);

    const emit_result emitted = writer.status();
    const asset_manifest &manifest = builder.manifest();
    out = emit_result{ emitted.status, manifest.entries.size(), manifest.unresolved.size() };
    if(emitted.status == emit_status::ok)
    {
        zip_writer sink(request.archive_path, showing, request.compression_level);
        out = sink.write(request.bundle_name + ".urdf", buffer.str(), manifest, request.dry_run);
    }
    if(out.status == emit_status::ok && builder.status() != emit_status::ok)
        out.status = builder.status();
    return manifest;
}

}

asset_manifest bundle_to_zip(const tree<double> &robot, source_stack &sources,
                             scanner_registry &registry, const zip_request &request,
                             emit_result &out, log_sink &log)
{
    return bundle_impl(robot, sources, registry, request, out, log);
}

asset_manifest bundle_to_zip(const model<double> &robot, source_stack &sources,
                             scanner_registry &registry, const zip_request &request,
                             emit_result &out, log_sink &log)
{
    detail::showing_log_sink showing(sources, log);
    const detail::packaged_model packaged(robot, detail::packaged_scope::extensions, sources, showing);
    return bundle_impl(packaged.robot(), sources, registry, request, out, log);
}

}
