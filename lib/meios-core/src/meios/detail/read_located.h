#ifndef HPP_GUARD_MEIOS_DETAIL_READ_LOCATED_H
#define HPP_GUARD_MEIOS_DETAIL_READ_LOCATED_H

#include "meios/io/text_reader.h"

namespace meios
{
class resolved_asset;
}

namespace meios::detail
{

text_read_result read_located(const resolved_asset &hit);

}

#endif
