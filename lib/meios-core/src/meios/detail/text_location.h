#ifndef HPP_GUARD_MEIOS_DETAIL_TEXT_LOCATION_H
#define HPP_GUARD_MEIOS_DETAIL_TEXT_LOCATION_H

#include "meios/diagnostic/source_location.h"

#include <pugixml.hpp>

#include <vector>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string_view>

namespace meios::detail
{

// Locates offsets exactly as offset_location does, by binary search over the line starts recorded once. The text is
// borrowed.
class line_index
{
public:
    explicit line_index(std::string_view text);

    std::string_view text() const;

    source_location locate(std::ptrdiff_t offset, const std::filesystem::path &file) const;

private:
    std::string_view m_text;
    std::vector<std::size_t> m_breaks;
};

std::int32_t offset_to_line(std::string_view text, std::ptrdiff_t offset);

source_location offset_location(std::string_view text, std::ptrdiff_t offset, const std::filesystem::path &file);

source_location node_location(pugi::xml_node node, const line_index &lines, const std::filesystem::path &file);

}

#endif
