#ifndef HPP_GUARD_MEIOS_DETAIL_FORBIDDEN_REFERENCE_H
#define HPP_GUARD_MEIOS_DETAIL_FORBIDDEN_REFERENCE_H

#include <string>
#include <cstddef>
#include <optional>
#include <string_view>

namespace meios::detail
{

struct forbidden_reference
{
    std::ptrdiff_t offset;
    std::string spelling;
};

std::optional<forbidden_reference> find_forbidden_reference(std::string_view source);

std::string forbidden_reference_message(const forbidden_reference &found);

}

#endif
