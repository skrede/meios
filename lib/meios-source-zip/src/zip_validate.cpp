#include "zip_validate.h"
#include "zip_collisions.h"

#include "meios/io/entry_name.h"

#include "meios/detail/utf8.h"
#include "meios/detail/escaped_controls.h"

#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <optional>
#include <string_view>

namespace meios::detail
{

namespace
{

std::optional<std::string> name_fault(std::string_view name)
{
    std::optional<entry_name_fault> fault = escaping_fault(name);
    if(!fault)
        fault = unportable_fault(name);
    return fault ? std::optional{"its name " + std::string(to_string(*fault))} : std::nullopt;
}

// The upper half of the attributes is a Unix st_mode. It is judged whatever system the archive claims to come from,
// since that claim is the archive's own.
std::optional<std::string> kind_fault(const zip_entry &entry)
{
    constexpr std::uint32_t link = 0120000, plain = 0100000, folder = 0040000, dos_folder = 0x10;
    const std::uint32_t type = (entry.attributes >> 16) & 0170000;
    const bool named_folder  = entry.name.ends_with('/');
    const bool marked_folder = type == folder || (entry.attributes & dos_folder) != 0;
    if(type == link)
        return "it is a symbolic link";
    if(type != 0 && type != plain && type != folder)
        return "it is neither a plain file nor a folder";
    if(named_folder ? type == plain : marked_folder)
        return "its name and its type disagree on whether it is a folder";
    if(named_folder && entry.bytes != 0)
        return "it is named as a folder and holds data";
    return std::nullopt;
}

std::optional<std::string> entry_fault(const zip_entry &entry)
{
    if(std::optional<std::string> fault = name_fault(plain_name(entry.name)))
        return fault;
    if(std::optional<std::string> fault = kind_fault(entry))
        return fault;
    if(entry.encrypted)
        return "it is encrypted";
    if(!entry.supported)
        return "it is stored by a method that cannot be read";
    return std::nullopt;
}

}

std::string_view plain_name(std::string_view stored)
{
    return stored.starts_with("./") ? stored.substr(2) : stored;
}

std::string shown_entry(std::string_view stored)
{
    std::string shown;
    shown.reserve(stored.size());
    for(std::size_t at = 0; at < stored.size();)
    {
        const utf8_point point = decode_utf8(stored, at);
        if(point.value == malformed_utf8 || (escaped_byte(point.value) && point.value != '\\'))
            append_visible_byte(shown, static_cast<std::uint8_t>(stored[at]));
        else if(escaped_point(point.value))
            append_visible_point(shown, point.value);
        else
            shown += stored.substr(at, point.length);
        at += point.length;
    }
    return shown;
}

expected<void, entry_refusal> validate_entries(const std::vector<zip_entry> &entries)
{
    for(const zip_entry &entry : entries)
    {
        if(entry.name == "./")
            continue;
        if(std::optional<std::string> fault = entry_fault(entry))
            return unexpected<entry_refusal>({diagnostic_code::archive_entry_refused, entry.name, std::move(*fault)});
    }
    if(std::optional<entry_refusal> collision = find_collision(entries))
        return unexpected<entry_refusal>(std::move(*collision));
    return {};
}

}
