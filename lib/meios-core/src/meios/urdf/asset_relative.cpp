#include "asset_uri.h"
#include "urdf_detail.h"

#include "meios/io/containment.h"
#include "meios/io/admitted_roots.h"
#include "meios/io/trimmed_element.h"
#include "meios/io/directory_source.h"

#include "meios/xacro/include_locate.h"

#include "meios/detail/asset_origins.h"

#include <pugixml.hpp>

#include <string>
#include <optional>
#include <filesystem>
#include <system_error>

namespace meios::detail
{

namespace
{

// Made absolute so a document named by a bare relative path does not false-refuse its siblings; a document with no path
// gives an empty base, so its relative references probe only the roots.
std::filesystem::path directory_of(const std::filesystem::path &document)
{
    return absolute_base(document).parent_path();
}

// A link to nothing and a status the filesystem could not answer both count as something there.
bool nothing_at(const std::filesystem::path &candidate)
{
    std::error_code error;
    return std::filesystem::symlink_status(candidate, error).type() == std::filesystem::file_type::not_found;
}

// A layer's root leads only a text that begins with it as the caller spelled it, which is what a find of that
// layer writes.
std::optional<std::filesystem::path> led_candidate(const std::string &uri, parse_context &ctx)
{
    if(std::optional<std::filesystem::path> led = led_by_relative_root(uri, ctx.package_roots))
        return led;
    return led_by_relative_root(uri, spelled_layer_roots(ctx.sources));
}

// Logs nothing, since a miss leaves the top-level document's directory to be tried. A layer that serves bytes has only a
// scratch copy on disk, and what lies beside that copy depends on what was read before.
std::optional<std::string> beside_writer(const std::string &uri, const writing_file &writer, const parse_context &ctx)
{
    const std::filesystem::path base = directory_of(writer.named);
    if(base.empty() || base == directory_of(ctx.document) || (writer.served && serves_bytes(ctx.sources, *writer.served)))
        return std::nullopt;
    const contained_read_result found = first_container(base / uri, writer.named, ctx);
    if(!found || !*found || (*found)->absent)
        return std::nullopt;
    std::error_code error;
    if(!std::filesystem::is_regular_file(status_as_kept((*found)->real, error)))
        return std::nullopt;
    return (*found)->real.string();
}

}

writing_file writer_of(const parse_context &ctx, pugi::xml_node node)
{
    return ctx.origins ? ctx.origins->get().writer_of(node) : writing_file{ctx.document, std::nullopt};
}

// The written form must not change what a path may reach, so a relative path is joined to a document's directory and held
// to the absolute path's containment rule. A find renders a relative root as configured, so its text may reach a mesh
// from a document outside the working directory.
std::optional<std::string> resolve_relative(const std::string &uri, const writing_file &writer, parse_context &ctx, const source_location &loc)
{
    if(std::optional<std::string> beside = beside_writer(uri, writer, ctx))
        return beside;
    const std::filesystem::path base = directory_of(ctx.document);
    if(base.empty() || nothing_at(base / uri))
        if(const std::optional<std::filesystem::path> led = led_candidate(uri, ctx))
            return resolve_contained(*led, ctx, loc, uri);
    return resolve_contained(base / uri, ctx, loc, uri);
}

}
