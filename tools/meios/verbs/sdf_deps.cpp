#include "sdf_deps.h"

#include "meios/records/link.h"
#include "meios/records/visual.h"
#include "meios/records/geometry.h"
#include "meios/records/collision.h"

#include <variant>

namespace meios::cli
{

namespace
{

void add_mesh(const geometry<double> &geom, manifest_builder &builder)
{
    if(const mesh<double> *shape = std::get_if<mesh<double>>(&geom.shape))
        builder.add_reference(reference_record{shape->filename, shape->resolved_path, false});
}

}

asset_manifest needed_assets(const model<double> &robot, manifest_builder &builder, scanner_registry &registry)
{
    for(const link<double> &node : robot.links)
    {
        for(const visual<double> &item : node.visuals)
            add_mesh(item.geom, builder);
        for(const collision<double> &item : node.collisions)
            add_mesh(item.geom, builder);
    }
    builder.close_over(registry);
    return builder.manifest();
}

}
