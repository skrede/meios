#include "zip_validate.h"
#include "zip_collisions.h"

#include "meios/io/entry_name.h"
#include "meios/io/path_grammar.h"

#include "meios/detail/utf8.h"
#include "meios/detail/escaped_controls.h"

#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <optional>
#include <algorithm>
#include <string_view>

namespace meios::detail
{

namespace
{

std::uint64_t finite(std::uint64_t asked, std::uint64_t fallback)
{
    return asked == 0 ? fallback : asked;
}

class declared_sizes
{
public:
    explicit declared_sizes(const zip_options &options)
            : m_total(0)
            , m_file_ceiling(finite(options.file_bytes, default_zip_file_bytes))
            , m_total_ceiling(finite(options.total_bytes, default_zip_total_bytes))
    {
    }

    // The total never passes its ceiling, so what is left of it cannot wrap, as a sum of declared sizes could.
    std::optional<std::string> fault_of(std::uint64_t bytes)
    {
        if(bytes > m_file_ceiling)
            return "it declares " + std::to_string(bytes) + " bytes, over the ceiling of " + std::to_string(m_file_ceiling) + " bytes for one file";
        if(bytes > m_total_ceiling - m_total)
            return "with it the archive declares more than the ceiling of " + std::to_string(m_total_ceiling) + " bytes in total";
        m_total += bytes;
        return std::nullopt;
    }

private:
    std::uint64_t m_total;
    std::uint64_t m_file_ceiling;
    std::uint64_t m_total_ceiling;
};

// Entries that share their data cost the time to inflate it once for each, which no ceiling on what is written bounds:
// https://www.bamsoftware.com/hacks/zipbomb/
std::optional<std::string> overlap_fault(std::uint64_t stored, std::uint64_t &left)
{
    if(stored > left)
        return "with it the entries store more bytes than the archive holds, so their data overlap";
    left -= stored;
    return std::nullopt;
}

std::optional<entry_name_fault> portable_fault(std::string_view name)
{
    const std::optional<entry_name_fault> fault = escaping_fault(name);
    return fault ? fault : unportable_fault(name);
}

std::optional<std::string> name_fault(std::string_view name)
{
    const std::optional<entry_name_fault> fault = portable_fault(name);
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

// The standard library may hold a directory open for each level it removes a tree through, so a deeper tree could outlast
// its source. Every system allows a process more open files than this.
std::optional<std::string> depth_fault(std::string_view name)
{
    constexpr std::ptrdiff_t ceiling = 128;
    if(std::ranges::count(name, '/') + (name.ends_with('/') ? 0 : 1) <= ceiling)
        return std::nullopt;
    return "its name has more than the ceiling of " + std::to_string(ceiling) + " elements";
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

std::optional<std::string> package_fault(std::string_view name)
{
    std::string why(package_name_fault(name));
    if(const std::optional<entry_name_fault> fault = portable_fault(name); fault && why.empty())
        why = "this name " + std::string(to_string(*fault));
    return why.empty() ? std::nullopt : std::optional{"no package can be named '" + shown_entry(name) + "': " + why};
}

expected<void, entry_refusal> validate_count(std::uint64_t entries, const zip_options &options)
{
    const std::uint64_t ceiling = finite(options.entries, default_zip_entries);
    if(entries <= ceiling)
        return {};
    return unexpected<entry_refusal>(
            {diagnostic_code::archive_limit_exceeded, std::nullopt, "it holds " + std::to_string(entries) + " entries, over the ceiling of " + std::to_string(ceiling)});
}

expected<void, entry_refusal> validate_entries(const std::vector<zip_entry> &entries, std::uint64_t archive_bytes, const zip_options &options)
{
    declared_sizes sizes(options);
    for(const zip_entry &entry : entries)
    {
        if(entry.name == "./")
            continue;
        if(std::optional<std::string> fault = entry_fault(entry))
            return unexpected<entry_refusal>({diagnostic_code::archive_entry_refused, entry.name, std::move(*fault)});
        if(std::optional<std::string> fault = depth_fault(plain_name(entry.name)))
            return unexpected<entry_refusal>({diagnostic_code::archive_limit_exceeded, entry.name, std::move(*fault)});
        if(std::optional<std::string> fault = sizes.fault_of(entry.bytes))
            return unexpected<entry_refusal>({diagnostic_code::archive_limit_exceeded, entry.name, std::move(*fault)});
        if(std::optional<std::string> fault = overlap_fault(entry.stored, archive_bytes))
            return unexpected<entry_refusal>({diagnostic_code::archive_entry_refused, entry.name, std::move(*fault)});
    }
    // Before the collisions, whose search holds each folder in memory.
    if(std::optional<entry_refusal> implied = find_implied_past(entries, finite(options.entries, default_zip_entries)))
        return unexpected<entry_refusal>(std::move(*implied));
    if(std::optional<entry_refusal> collision = find_collision(entries))
        return unexpected<entry_refusal>(std::move(*collision));
    return {};
}

}
