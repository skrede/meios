#ifndef HPP_GUARD_MEIOS_YAML_DOCUMENT_BREAKS_H
#define HPP_GUARD_MEIOS_YAML_DOCUMENT_BREAKS_H

#include <span>
#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace meios::detail
{

struct separator
{
    std::size_t at;
    std::uint32_t point;
};

struct breaks_read
{
    std::string text;
    std::vector<separator> separators;
};

breaks_read line_breaks_read(std::string_view text);

std::string break_spelled(std::string_view text, std::size_t &at, std::span<const separator> &ahead);

}

#endif
