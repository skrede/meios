#include "text_location.h"
#include "document_text.h"

#include <cstddef>
#include <cstdint>
#include <algorithm>
#include <string_view>

namespace meios::detail
{

line_index::line_index(std::string_view text)
        : m_text(text)
        , m_breaks()
{
    for(std::size_t at = text.find('\n'); at != std::string_view::npos; at = text.find('\n', at + 1))
        m_breaks.push_back(at);
}

std::string_view line_index::text() const
{
    return m_text;
}

source_location line_index::locate(std::ptrdiff_t offset, const std::filesystem::path &file) const
{
    const std::size_t stop   = offset < 0 ? 0 : std::min(static_cast<std::size_t>(offset), m_text.size());
    const auto after         = std::ranges::lower_bound(m_breaks, stop);
    const std::size_t before = static_cast<std::size_t>(after - m_breaks.begin());
    const std::size_t begin  = before == 0 ? (m_text.starts_with(utf8_mark) ? utf8_mark.size() : 0) : m_breaks[before - 1] + 1;
    const std::size_t column = std::max(stop, begin) - begin + 1;
    return source_location{file, static_cast<std::int32_t>(before + 1), static_cast<std::int32_t>(column)};
}

source_location offset_location(std::string_view text, std::ptrdiff_t offset, const std::filesystem::path &file)
{
    return line_index(text).locate(offset, file);
}

source_location node_location(pugi::xml_node node, const line_index &lines, const std::filesystem::path &file)
{
    return lines.locate(node.offset_debug(), file);
}

}
