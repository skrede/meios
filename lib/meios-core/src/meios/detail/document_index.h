#ifndef HPP_GUARD_MEIOS_DETAIL_DOCUMENT_INDEX_H
#define HPP_GUARD_MEIOS_DETAIL_DOCUMENT_INDEX_H

#include "text_location.h"
#include "attr_value_replay.h"

#include "meios/diagnostic/source_location.h"

#include <pugixml.hpp>

#include <map>
#include <vector>
#include <cstddef>
#include <filesystem>
#include <string_view>

namespace meios::detail
{

// Locates the nodes of one parsed document and the tokens in its attribute values, reading each start tag once. The
// text is borrowed, and the nodes asked about must live as long as the index.
class document_index
{
    struct start_tag
    {
        std::size_t position;
        bool confirmed;
        replayed_value value;
        std::vector<value_span> spans;
        std::vector<pugi::xml_attribute> attributes;
    };

public:
    explicit document_index(std::string_view text);

    source_location node(pugi::xml_node node, const std::filesystem::path &file) const;

    // decoded_offset indexes the decoded attribute value. A decode confirmed against pugixml yields the token's column,
    // a divergence the value-start column, and a value the raw tag cannot place returns fallback.
    source_location token(pugi::xml_node host, std::size_t attr_index, std::size_t decoded_offset, const source_location &fallback);

private:
    line_index m_lines;
    // By node and not by offset, since a host of another document may stand at the same offset. Each tag keeps its own
    // last value: a deferred read between two expressions of one value decodes a value of another tag.
    std::map<pugi::xml_node, start_tag> m_tags;

    start_tag &tag_of(pugi::xml_node host);

    void decode(start_tag &tag, std::size_t attr_index) const;
};

}

#endif
