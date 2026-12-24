#include "read_located.h"

#include "meios/io/text_reader.h"
#include "meios/io/resolved_asset.h"

namespace meios::detail
{

// meios::detail also declares two-argument readers of both these names, so an unqualified call
// here would resolve to whichever declaration this translation unit happened to see first. A directory
// layer reports a canonical relative and a byte-serving layer the written one, which has no link to resolve.
text_read_result read_located(const resolved_asset &hit)
{
    if(hit.source_root() && hit.source_relative())
        return meios::read_text_file_under(*hit.source_root(), hit.source_relative()->lexically_normal());
    return meios::read_text_file(hit.path());
}

}
