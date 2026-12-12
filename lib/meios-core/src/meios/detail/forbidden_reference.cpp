#include "forbidden_reference.h"

#include "meios/detail/utf8.h"

#include <pugixml.hpp>

#include <string>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <algorithm>
#include <functional>
#include <string_view>

namespace meios::detail
{

namespace
{

std::uint32_t digit_value(char c)
{
    const auto byte = static_cast<unsigned char>(c);
    return std::isdigit(byte) != 0 ? static_cast<std::uint32_t>(byte - '0') : std::isxdigit(byte) != 0 ? static_cast<std::uint32_t>((byte | 0x20) - 'a' + 10) : 16U;
}

// pugixml's strconv_escape grammar ("&#x" takes a lowercase x only); saturating where it wraps judges a long decimal truly.
std::optional<std::string_view> read_reference(std::string_view value, std::size_t at, std::uint32_t &point)
{
    const bool hex           = value.substr(at, 3) == "&#x";
    const std::uint32_t base = hex ? 16U : 10U;
    const std::size_t first  = at + (hex ? 3U : 2U);
    std::size_t i            = first;
    for(std::uint32_t digit = 0; i < value.size() && (digit = digit_value(value[i])) < base; ++i)
        point = std::min<std::uint32_t>(point * base + digit, 0x110000);
    if(i == first || i == value.size() || value[i] != ';')
        return std::nullopt;
    return value.substr(at, i + 1 - at);
}

std::optional<std::string_view> first_in_value(std::string_view value)
{
    for(std::size_t at = value.find("&#"); at != std::string_view::npos; at = value.find("&#", at + 1))
    {
        std::uint32_t point                            = 0;
        const std::optional<std::string_view> spelling = read_reference(value, at, point);
        if(spelling && !xml_char(static_cast<char32_t>(point)))
            return spelling;
    }
    return std::nullopt;
}

std::ptrdiff_t offset_of(const char *at, pugi::xml_node host, const std::string &copy)
{
    const std::less<const char *> before;
    const bool inside = !before(at, copy.data()) && before(at, copy.data() + copy.size());
    return inside ? at - copy.data() : std::max<std::ptrdiff_t>(host.offset_debug(), 0);
}

std::optional<forbidden_reference> first_in_node(pugi::xml_node node, const std::string &copy)
{
    std::optional<std::string_view> spelling = node.type() == pugi::node_pcdata ? first_in_value(node.value()) : std::nullopt;
    for(pugi::xml_attribute attr = node.first_attribute(); attr && !spelling; attr = attr.next_attribute())
        spelling = first_in_value(attr.value());
    if(!spelling)
        return std::nullopt;
    return forbidden_reference{offset_of(spelling->data(), node, copy), std::string(*spelling)};
}

pugi::xml_node next_in_document_order(pugi::xml_node node)
{
    if(node.first_child())
        return node.first_child();
    while(node && !node.next_sibling())
        node = node.parent();
    return node ? node.next_sibling() : node;
}

}

// pugixml decodes a reference with no Char check and &#0; leaves no trace decoded, so this reads a second, raw parse.
std::optional<forbidden_reference> find_forbidden_reference(std::string_view source)
{
    std::string copy(source);
    pugi::xml_document doc;
    if(!doc.load_buffer_inplace(copy.data(), copy.size(), pugi::parse_minimal))
        return std::nullopt;
    for(pugi::xml_node node = doc.first_child(); node; node = next_in_document_order(node))
        if(std::optional<forbidden_reference> found = first_in_node(node, copy))
            return found;
    return std::nullopt;
}

std::string forbidden_reference_message(const forbidden_reference &found)
{
    return "the character reference " + found.spelling + " names a character XML 1.0 does not allow";
}

}
