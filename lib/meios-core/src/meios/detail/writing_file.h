#ifndef HPP_GUARD_MEIOS_DETAIL_WRITING_FILE_H
#define HPP_GUARD_MEIOS_DETAIL_WRITING_FILE_H

#include "served_document.h"

#include <optional>
#include <filesystem>

namespace meios::detail
{

// Named as it was opened or included, never canonicalized, and served only where a source layer answered it.
struct writing_file
{
    std::filesystem::path named;
    std::optional<served_document> served;
};

}

#endif
