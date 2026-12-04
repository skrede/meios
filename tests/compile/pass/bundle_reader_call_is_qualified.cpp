// meios::detail declares two-argument readers of the same names in this core-private header, and unqualified
// lookup stops at the first namespace declaring a name, so only this include order exposes an unqualified call.
#include "meios/io/text_reader_operations.h"

#include <meios/io/resolved_asset.h>
#include <meios/bundle/asset_bytes.h>

#include <filesystem>

meios::text_read_result read_through_bundle_header(const std::filesystem::path &path)
{
    return meios::detail::read_asset_bytes(meios::resolved_asset{path});
}
