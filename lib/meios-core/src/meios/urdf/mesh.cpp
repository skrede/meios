#include "asset_uri.h"
#include "urdf_detail.h"

#include "meios/records/geometry.h"

#include <utility>

namespace meios::detail
{

void resolve_mesh(mesh<double> &shape, const writing_file &writer, parse_context &ctx, const source_location &loc)
{
    resolved_reference found = resolve_reference(shape.filename, writer, ctx, loc);
    shape.filename           = std::move(found.text);
    shape.resolved_path      = std::move(found.path);
}

}
