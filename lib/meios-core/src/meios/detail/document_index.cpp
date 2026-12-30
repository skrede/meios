#include "document_index.h"

#include <limits>
#include <cstddef>
#include <utility>
#include <filesystem>
#include <string_view>

namespace meios::detail
{

namespace
{

constexpr std::size_t undecoded = std::numeric_limits<std::size_t>::max();

}

document_index::document_index(std::string_view text)
        : m_lines(text)
        , m_tags()
{
}

source_location document_index::node(pugi::xml_node node, const std::filesystem::path &file) const
{
    return node_location(node, m_lines, file);
}

source_location document_index::token(pugi::xml_node host, std::size_t attr_index, std::size_t decoded_offset, const source_location &fallback)
{
    const std::ptrdiff_t node_off = host.offset_debug();
    if(node_off < 0 || static_cast<std::size_t>(node_off) >= m_lines.text().size())
        return fallback;
    start_tag &tag = tag_of(host);
    if(attr_index >= tag.spans.size() || attr_index >= tag.attributes.size())
        return fallback;
    if(tag.position != attr_index)
        decode(tag, attr_index);
    const bool placed    = tag.confirmed && decoded_offset < tag.value.raw_at.size();
    const std::size_t at = placed ? tag.value.raw_at[decoded_offset] : tag.value.start;
    return m_lines.locate(static_cast<std::ptrdiff_t>(at), fallback.file);
}

document_index::start_tag &document_index::tag_of(pugi::xml_node host)
{
    const auto known = m_tags.find(host);
    if(known != m_tags.end())
        return known->second;
    start_tag tag{undecoded, false, {}, attr_value_spans(m_lines.text(), static_cast<std::size_t>(host.offset_debug())), {}};
    for(pugi::xml_attribute attr : host.attributes())
        tag.attributes.push_back(attr);
    return m_tags.emplace(host, std::move(tag)).first->second;
}

// Only a decode that reproduces the DOM value byte for byte proves the map mirrors pugixml for this value; on a
// divergence, or an offset the map cannot place, a coarse value-start column beats a confidently wrong one.
void document_index::decode(start_tag &tag, std::size_t attr_index) const
{
    tag.value     = replay_attr_value(m_lines.text(), tag.spans[attr_index]);
    tag.confirmed = std::string_view(tag.value.decoded) == std::string_view(tag.attributes[attr_index].value());
    tag.position  = attr_index;
}

}
