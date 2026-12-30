#ifndef HPP_GUARD_MEIOS_SDF_SDF_LOAD_OPTIONS_H
#define HPP_GUARD_MEIOS_SDF_SDF_LOAD_OPTIONS_H

#include "meios/sdf/plugin_policy.h"

#include "meios/load/common_load_options.h"

namespace meios
{

struct sdf_load_options : common_load_options
{
    sdf_load_options()
            : common_load_options()
            , plugins(plugin_policy::refuse)
    {
    }

    plugin_policy plugins;
};

}

#endif
