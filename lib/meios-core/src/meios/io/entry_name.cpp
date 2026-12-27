#include "meios/io/entry_name.h"

#include <string>
#include <optional>
#include <filesystem>
#include <string_view>

namespace meios::detail
{

namespace
{

bool leading_drive(std::string_view name)
{
    const bool letter = !name.empty() && ((name[0] >= 'A' && name[0] <= 'Z') || (name[0] >= 'a' && name[0] <= 'z'));
    return letter && name.size() >= 2 && name[1] == ':';
}

bool climbs(std::string_view name)
{
    return ('/' + std::string(name) + '/').find("/../") != std::string::npos;
}

}

std::string_view to_string(entry_name_fault fault)
{
    switch(fault)
    {
        case entry_name_fault::empty:         return "is empty";
        case entry_name_fault::backslash:     return "holds a backslash";
        case entry_name_fault::drive:         return "begins with a drive letter and colon";
        case entry_name_fault::rooted:        return "begins with a slash";
        case entry_name_fault::climbing:      return "holds a `..` element";
        case entry_name_fault::malformed:     return "is not valid UTF-8";
        case entry_name_fault::control:       return "holds a control character";
        case entry_name_fault::character:     return "holds a character Windows allows in no name";
        case entry_name_fault::trimmed:       return "holds an element ending in a dot or a space";
        case entry_name_fault::reserved:      return "holds a device name Windows reserves";
        case entry_name_fault::dot:           return "holds a `.` element";
        case entry_name_fault::empty_element: return "holds an empty element";
    }
    return "is unusable";
}

std::optional<entry_name_fault> escaping_fault(std::string_view name)
{
    if(name.empty())
        return entry_name_fault::empty;
    if(name.find('\\') != std::string_view::npos)
        return entry_name_fault::backslash;
    if(leading_drive(name))
        return entry_name_fault::drive;
    if(name.front() == '/')
        return entry_name_fault::rooted;
    if(climbs(name))
        return entry_name_fault::climbing;
    return std::nullopt;
}

std::string folded_name(std::string_view name)
{
    std::string folded(name);
    for(char &c : folded)
        if(c >= 'A' && c <= 'Z')
            c = static_cast<char>(c - 'A' + 'a');
    return folded;
}

std::filesystem::path entry_path(std::string_view name)
{
    return std::filesystem::path(std::u8string(name.begin(), name.end()));
}

}
