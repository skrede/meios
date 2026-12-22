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

// Locates offsets exactly as offset_location does, by binary search over the line starts recorded once.
class line_index
{
public:
    explicit line_index(std::string_view text);

    source_location locate(std::ptrdiff_t offset, const std::filesystem::path &file) const;

private:
    std::size_t m_size;
    std::vector<std::size_t> m_breaks;
};

std::int32_t offset_to_line(std::string_view text, std::ptrdiff_t offset);

source_location offset_location(std::string_view text, std::ptrdiff_t offset, const std::filesystem::path &file);

source_location node_location(pugi::xml_node node, std::string_view text, const std::filesystem::path &file);

// decoded_offset indexes the decoded attribute value. A decode confirmed against pugixml yields the token's column, a
// divergence the value-start column, and a value the raw tag cannot place returns fallback.
source_location refine_attr_column(std::string_view text, pugi::xml_node host, std::size_t attr_index, std::size_t decoded_offset, const source_location &fallback);

}

#endif
