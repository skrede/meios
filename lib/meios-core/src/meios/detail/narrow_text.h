#ifndef HPP_GUARD_MEIOS_DETAIL_NARROW_TEXT_H
#define HPP_GUARD_MEIOS_DETAIL_NARROW_TEXT_H

#include <string>
#include <filesystem>

namespace meios::detail
{

// The path as string() spells it. MSVC's string() throws for a name the active code page cannot spell; the UTF-8
// spelling then stands in, and for an unpaired surrogate, which has none, a question mark.
std::string narrow_text(const std::filesystem::path &path);

}

#endif
