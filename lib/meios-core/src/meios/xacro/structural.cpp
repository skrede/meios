#include "deferred_read.h"
#include "include_routes.h"
#include "namespace_lift.h"
#include "expand_document.h"
#include "structural_detail.h"

#include "meios/xacro/structural.h"

#include "meios/io/containment.h"
#include "meios/io/admitted_roots.h"
#include "meios/io/unpacked_display.h"

#include "meios/urdf/load_display.h"

#include "meios/detail/writing_file.h"
#include "meios/detail/asset_origins.h"
#include "meios/detail/document_text.h"
#include "meios/detail/text_location.h"
#include "meios/detail/document_index.h"
#include "meios/detail/forbidden_reference.h"

#include "meios/diagnostic/level.h"
#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/diagnostic_code.h"

#include <pugixml.hpp>

#include <string>
#include <memory>
#include <vector>
#include <sstream>
#include <utility>
#include <optional>
#include <filesystem>
#include <string_view>
#include <system_error>

namespace meios
{

namespace
{

// The top-level document's directories admit like any root, so only the including document's are answered as named.
detail::root_set expansion_roots(detail::expand_ctx &ctx, const std::filesystem::path &document)
{
    detail::root_set roots;
    if(document.empty())
        detail::admit(roots, ctx.includes.unnamed_document_directory);
    detail::admit_document(roots, document);
    for(detail::admitted_root &root : roots.roots)
        root.named_directory = false;
    detail::admit_package_roots(roots, ctx.package_roots, true);
    detail::admit_layers(roots, ctx.sources);
    return roots;
}

void seed_document(detail::expand_ctx &ctx, std::string_view source, const detail::writing_file &top)
{
    const std::filesystem::path &document = top.named;
    std::error_code canon_ec;
    std::filesystem::path canonical_key = std::filesystem::weakly_canonical(document, canon_ec);
    ctx.include_stack.push_back(canon_ec ? document : canonical_key);
    ctx.scope.set_unnamed_document_directory(ctx.includes.unnamed_document_directory);
    ctx.origins.push_back(detail::emit_origin{ document, std::make_shared<detail::document_index>(source), ctx.writers.enter(top) });
    ctx.served   = top.served;
    ctx.scope.set_active_document(document, detail::reads_served_bytes(ctx));
    ctx.admitted = expansion_roots(ctx, document);
    detail::note_served_bytes(ctx, document);
}

unexpected<expansion_error> refuse(const detail::expand_ctx &ctx,
                                   const std::filesystem::path &document)
{
    return unexpected<expansion_error>(detail::terminal_of(ctx, document));
}

unexpected<expansion_error> refuse_parse(detail::expand_ctx &ctx, std::string_view source,
                                         const std::filesystem::path &document,
                                         const pugi::xml_parse_result &parsed)
{
    const source_location at = detail::offset_location(source, parsed.offset, document);
    const std::string message = "xacro parse error: " + detail::parse_failure(source, parsed.description());
    detail::record_terminal(ctx, at, diagnostic_code::xacro_parse_error, message);
    ctx.log.log(level::error, diagnostic_code::xacro_parse_error, at, message);
    return refuse(ctx, document);
}

bool walk_document(detail::expand_ctx &ctx, const pugi::xml_document &doc, pugi::xml_document &result, const std::filesystem::path &document)
{
    bool ok                                 = true;
    const pugi::xml_node root               = doc.document_element();
    const std::optional<std::string> target = detail::target_namespace(ctx, root, root.attribute("xacro:targetNamespace"), document, ok);
    if(!ok)
        return false;
    for(pugi::xml_node child : doc.children())
        if(!detail::process_node(ctx, child, result, document))
            return false;
    if(target && result.document_element())
        detail::declare_default_namespace(result.document_element(), *target);
    return ctx.ok;
}

expected<detail::document_expansion, expansion_error> written_out(detail::expand_ctx &ctx, const pugi::xml_document &result, const std::filesystem::path &document)
{
    std::optional<detail::asset_origins> origins = ctx.writers.origins_of(result);
    if(!origins)
    {
        detail::fail(ctx, source_location{ document, 0, 0 }, diagnostic_code::xacro_structural_error, "the file of an asset reference was lost while expanding the document");
        return refuse(ctx, document);
    }
    std::ostringstream out;
    result.save(out, "", pugi::format_raw);
    return detail::document_expansion{ expansion{ out.str(), ctx.session.counters.constructs }, std::move(*origins) };
}

}

bool detail::references_allowed(expand_ctx &ctx, std::string_view text, const std::filesystem::path &file, std::string_view prefix)
{
    const std::optional<forbidden_reference> hit = find_forbidden_reference(text);
    if(hit)
        fail(ctx, offset_location(text, hit->offset, file), diagnostic_code::xacro_parse_error, std::string(prefix) + forbidden_reference_message(*hit));
    return !hit;
}

// pugixml's default parse flags never load a DTD or resolve external entities, so an XXE or entity-expansion payload
// has no effect; keep it at parse_default.
expected<detail::document_expansion, expansion_error> detail::expand_document(std::string_view source, eval_scope &scope, source_stack &sources, const writing_file &document,
                                                                              const expansion_limits &limits, eval_policy policy, const std::shared_ptr<evaluator_handle> &backend, log_sink &log,
                                                                              const include_options &includes, const std::vector<std::filesystem::path> &package_roots)
{
    const std::optional<std::string> converted = converted_document(source);
    if(converted)
        source = *converted;
    expand_ctx ctx(scope, sources, limits, includes, package_roots, policy, backend, log);
    const resolver_guard resolver(ctx);
    pugi::xml_document &doc = ctx.park();
    pugi::xml_parse_result parsed = doc.load_buffer(source.data(), source.size());
    if(!parsed)
        return refuse_parse(ctx, source, document.named, parsed);
    if(!references_allowed(ctx, source, document.named, "xacro parse error: "))
        return refuse(ctx, document.named);
    seed_document(ctx, source, document);
    pugi::xml_document result;
    if(!walk_document(ctx, doc, result, document.named))
        return refuse(ctx, document.named);
    return written_out(ctx, result, document.named);
}

expected<expansion, expansion_error> expand(std::string_view source, eval_scope &scope,
                                            source_stack &sources,
                                            const std::filesystem::path &document,
                                            const expansion_limits &limits, eval_policy policy,
                                            const std::shared_ptr<evaluator_handle> &backend,
                                            log_sink &log, const include_options &includes,
                                            const std::vector<std::filesystem::path> &package_roots)
{
    detail::showing_log_sink showing(sources, log);
    expected<detail::document_expansion, expansion_error> traced =
            detail::expand_document(source, scope, sources, detail::writing_file{ document, std::nullopt }, limits, policy, backend, showing, includes, package_roots);
    if(!traced)
        return unexpected<expansion_error>(detail::shown_error(std::move(traced.error()), sources));
    return std::move(traced->expanded);
}

expected<expansion, expansion_error> expand(std::string_view source, eval_scope &scope,
                                            source_stack &sources,
                                            const std::filesystem::path &document,
                                            const expansion_limits &limits, log_sink &log)
{
    return expand(source, scope, sources, document, limits, eval_policy::fail, {}, log);
}

}
