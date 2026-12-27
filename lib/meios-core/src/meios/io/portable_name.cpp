#include "meios/io/entry_name.h"

#include "meios/detail/utf8.h"

#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <algorithm>
#include <string_view>

namespace meios::detail
{

namespace
{

bool utf8_text(std::string_view text)
{
    for(std::size_t at = 0; at < text.size();)
    {
        const utf8_point point = decode_utf8(text, at);
        if(point.value == malformed_utf8)
            return false;
        at += point.length;
    }
    return true;
}

bool control_byte(char c)
{
    const auto byte = static_cast<std::uint8_t>(c);
    return byte < 0x20 || byte == 0x7F;
}

// The one trailing slash that marks a directory ends its last element and begins no other.
std::vector<std::string_view> elements_of(std::string_view name)
{
    if(name.ends_with('/'))
        name.remove_suffix(1);
    std::vector<std::string_view> elements;
    for(std::size_t slash = name.find('/'); slash != std::string_view::npos; slash = name.find('/'))
    {
        elements.push_back(name.substr(0, slash));
        name.remove_prefix(slash + 1);
    }
    elements.push_back(name);
    return elements;
}

bool ends_trimmed(std::string_view element)
{
    return element != "." && (element.ends_with('.') || element.ends_with(' '));
}

bool device_digit(std::string_view text)
{
    const bool ascii = text.size() == 1 && text[0] >= '0' && text[0] <= '9';
    return ascii || text == "\xC2\xB9" || text == "\xC2\xB2" || text == "\xC2\xB3";
}

bool reserved_device(std::string_view element)
{
    constexpr std::string_view whole[] = {"con", "prn", "aux", "nul", "conin$", "conout$"};
    const std::string_view stem        = element.substr(0, element.find('.'));
    const std::string name             = folded_name(stem.substr(0, stem.find_last_not_of(' ') + 1));
    if(std::ranges::find(whole, name) != std::ranges::end(whole))
        return true;
    return (name.starts_with("com") || name.starts_with("lpt")) && device_digit(std::string_view(name).substr(3));
}

std::optional<entry_name_fault> element_fault(std::string_view name)
{
    const std::vector<std::string_view> elements = elements_of(name);
    if(std::ranges::any_of(elements, ends_trimmed))
        return entry_name_fault::trimmed;
    if(std::ranges::any_of(elements, reserved_device))
        return entry_name_fault::reserved;
    if(std::ranges::find(elements, ".") != elements.end())
        return entry_name_fault::dot;
    if(std::ranges::find(elements, "") != elements.end())
        return entry_name_fault::empty_element;
    return std::nullopt;
}

}

// Microsoft, "Naming Files, Paths, and Namespaces": the characters, endings and device names Windows refuses. The
// console's own two devices and the digit zero are refused beside the names listed there.
std::optional<entry_name_fault> unportable_fault(std::string_view name)
{
    if(!utf8_text(name))
        return entry_name_fault::malformed;
    if(std::ranges::any_of(name, control_byte))
        return entry_name_fault::control;
    if(name.find_first_of(":<>\"|?*") != std::string_view::npos)
        return entry_name_fault::character;
    return element_fault(name);
}

}
