#ifndef HPP_GUARD_MEIOS_CLI_SDF_DEPS_H
#define HPP_GUARD_MEIOS_CLI_SDF_DEPS_H

#include "meios/model/model.h"

#include "meios/bundle/manifest.h"
#include "meios/bundle/scanner_registry.h"

namespace meios::cli
{

// In the order in which bundling the model as URDF would meet the assets, but without writing it, so a model that URDF
// cannot hold has its assets listed too.
asset_manifest needed_assets(const model<double> &robot, manifest_builder &builder, scanner_registry &registry);

}

#endif
