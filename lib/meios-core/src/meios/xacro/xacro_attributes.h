#ifndef HPP_GUARD_MEIOS_XACRO_XACRO_ATTRIBUTES_H
#define HPP_GUARD_MEIOS_XACRO_XACRO_ATTRIBUTES_H

#include "dispatch_view.h"
#include "expand_context.h"

#include <span>
#include <string_view>

namespace meios::detail
{

// Comma-separated as the derived construct record spells them, so a test can hold every row to that record. An
// element that does not warn reads its other attributes as parameters or content.
struct attribute_row
{
    std::string_view tag;
    std::string_view required;
    std::string_view optional;
    bool warns;
};

std::span<const attribute_row> attribute_rows();

// Refuses the first absent required attribute in list order, one present but empty not being absent; else warns once
// per unlisted attribute in document order, apart from an xmlns: declaration and one a rename consumed.
bool check_attributes(expand_ctx &ctx, const dispatch_view &view);

}

#endif
