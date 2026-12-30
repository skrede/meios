#ifndef HPP_GUARD_MEIOS_MODEL_LOAD_COMMON_LOAD_OPTIONS_H
#define HPP_GUARD_MEIOS_MODEL_LOAD_COMMON_LOAD_OPTIONS_H

#include "meios/diagnostic/strictness.h"
#include "meios/diagnostic/missing_asset.h"

#include <vector>
#include <filesystem>

namespace meios
{

struct common_load_options
{
    common_load_options()
        : on_missing(missing_asset::fail),
          strict(strictness::fail),
          package_roots()
    {
    }

    missing_asset on_missing;
    strictness strict;
    std::vector<std::filesystem::path> package_roots;
};

}

#endif
