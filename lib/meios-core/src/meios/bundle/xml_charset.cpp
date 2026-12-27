#include "writer_detail.h"

#include "meios/detail/utf8.h"

#include <pugixml.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <ostream>
#include <optional>
#include <functional>
#include <string_view>

namespace meios::detail
{

namespace
{

int sequence_length(unsigned char lead)
{
    if(lead < 0x80)
        return 1;
    if((lead >> 5) == 0x6)
        return 2;
    if((lead >> 4) == 0xE)
        return 3;
    if((lead >> 3) == 0x1E)
        return 4;
    return 0;
}

bool decode(std::string_view text, std::size_t &i, char32_t &cp)
{
    const unsigned char lead = static_cast<unsigned char>(text[i]);
    const int length = sequence_length(lead);
    if(length == 0 || i + static_cast<std::size_t>(length) > text.size())
        return false;
    static const char32_t lead_mask[5] = { 0, 0x7F, 0x1F, 0x0F, 0x07 };
    cp = lead & lead_mask[length];
    for(int k = 1; k < length; ++k)
    {
        const unsigned char byte = static_cast<unsigned char>(text[i + static_cast<std::size_t>(k)]);
        if((byte >> 6) != 0x2)
            return false;
        cp = (cp << 6) | (byte & 0x3F);
    }
    static const char32_t lead_min[5] = { 0, 0, 0x80, 0x800, 0x10000 };
    if(cp < lead_min[length])
        return false;
    i += static_cast<std::size_t>(length);
    return true;
}

// pugixml keeps a value as a C string, so a NUL would end it silently; the overlong pair keeps it visible to the
// charset check, which refuses before anything is written.
std::string visible_nul(std::string_view text)
{
    std::string stored(text);
    for(std::size_t at = stored.find('\0'); at != std::string::npos; at = stored.find('\0', at + 2))
        stored.replace(at, 1, "\xC0\x80");
    return stored;
}

// A parser turns a raw carriage return into a line feed (XML 1.0, section 2.11, https://www.w3.org/TR/xml/#sec-line-ends),
// and pugixml escapes one in an attribute value only.
class escaping_writer : public pugi::xml_writer
{
public:
    explicit escaping_writer(std::ostream &out)
        : m_out(out)
    {}

    void write(const void *data, std::size_t size) override
    {
        std::string_view rest(static_cast<const char *>(data), size);
        for(std::size_t at = rest.find('\r'); at != std::string_view::npos; at = rest.find('\r'))
        {
            put(rest.substr(0, at));
            put("&#13;");
            rest.remove_prefix(at + 1);
        }
        put(rest);
    }

private:
    std::ostream &m_out;

    void put(std::string_view bytes)
    {
        m_out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    }
};

}

bool xml10_char_ok(std::string_view text)
{
    std::size_t i = 0;
    while(i < text.size())
    {
        char32_t cp = 0;
        if(!decode(text, i, cp) || !xml_char(cp))
            return false;
    }
    return true;
}

void set_record_text(pugi::xml_attribute attribute, std::string_view text)
{
    attribute.set_value(visible_nul(text).c_str());
}

void set_record_text(pugi::xml_node text_node, std::string_view text)
{
    text_node.set_value(visible_nul(text).c_str());
}

// Pre-order with an explicit stack, so the first holder reported is the first in the document and an extension tree
// costs no call stack.
std::optional<text_holder> first_holder(pugi::xml_node root, const std::function<bool(std::string_view)> &holds)
{
    std::vector<pugi::xml_node> open{ root };
    while(!open.empty())
    {
        const pugi::xml_node node = open.back();
        open.pop_back();
        if(node.type() == pugi::node_pcdata && holds(node.value()))
            return text_holder{ node.parent(), {} };
        for(pugi::xml_attribute attr : node.attributes())
            if(holds(attr.value()))
                return text_holder{ node, attr };
        for(pugi::xml_node child = node.last_child(); child; child = child.previous_sibling())
            open.push_back(child);
    }
    return std::nullopt;
}

std::optional<std::string> unencodable_holder(pugi::xml_node root)
{
    const std::optional<text_holder> held = first_holder(root, [](std::string_view text) { return !xml10_char_ok(text); });
    if(!held)
        return std::nullopt;
    return held->attribute ? "attribute '" + std::string(held->attribute.name()) + "'" : "the text of <" + std::string(held->element.name()) + ">";
}

void save_document(const pugi::xml_document &doc, std::ostream &out)
{
    escaping_writer writer(out);
    doc.save(writer, "  ");
}

}
