#include "asset_uri.h"

#include "meios/io/uri_decode.h"

#include <string>
#include <cstddef>
#include <optional>
#include <filesystem>
#include <string_view>

namespace meios::detail
{

namespace
{

bool alphabetic(char c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

bool scheme_body(char c)
{
    return alphabetic(c) || (c >= '0' && c <= '9') || c == '+' || c == '-' || c == '.';
}

// RFC 8089 appendix E.2 spells an authority-less DOS drive as file:///c:/path, so the separator before the drive
// belongs to the URI grammar. It is recognized by shape on every platform; the separator after the colon tells a drive
// from a component that merely holds one.
std::string_view strip_drive_separator(std::string_view text)
{
    if(text.size() >= 4 && text[0] == '/' && text[2] == ':' && alphabetic(text[1]) && (text[3] == '/' || text[3] == '\\'))
        return text.substr(1);
    return text;
}

}

// RFC 3986 section 3.1: scheme = ALPHA *( ALPHA / DIGIT / "+" / "-" / "." ). The alphabetic first character keeps a
// filename opening with a digit and two slashes from reading as a scheme.
std::optional<std::string_view> scheme_of(std::string_view uri)
{
    const std::size_t mark = uri.find("://");
    if(mark == 0 || mark == std::string_view::npos)
        return std::nullopt;
    const std::string_view head = uri.substr(0, mark);
    if(!alphabetic(head.front()))
        return std::nullopt;
    for(char c : head)
    {
        if(!scheme_body(c))
            return std::nullopt;
    }
    return head;
}

std::string_view after_scheme(std::string_view uri)
{
    const std::optional<std::string_view> scheme = scheme_of(uri);
    return scheme ? uri.substr(scheme->size() + std::string_view("://").size()) : uri;
}

// A scheme needs two slashes, never a bare colon before the first separator: refusing on the colon would misread every
// Windows drive path as a one-letter scheme.
asset_uri_form classify_asset_uri(std::string_view uri)
{
    const std::optional<std::string_view> scheme = scheme_of(uri);
    if(scheme == "package" || scheme == "model")
        return asset_uri_form::package;
    if(scheme == "file")
        return asset_uri_form::absolute;
    if(scheme)
        return asset_uri_form::foreign_scheme;
    return std::filesystem::path(uri).is_absolute() ? asset_uri_form::absolute
                                                    : asset_uri_form::relative;
}

// RFC 8089 section 2 places the authority between the two slashes and the next separator. The drive shape is exempted
// here, by its text on every platform, because reading it as a host would refuse the accepted file://c:/path.
std::string_view file_authority(std::string_view uri)
{
    constexpr std::string_view prefix = "file://";
    if(!uri.starts_with(prefix))
        return {};
    const std::string_view rest = uri.substr(prefix.size());
    const std::size_t end = rest.find('/');
    const std::string_view head = end == std::string_view::npos ? rest : rest.substr(0, end);
    if(head.size() == 2 && head[1] == ':' && alphabetic(head[0]))
        return {};
    return head;
}

std::string file_uri_to_path(std::string_view uri)
{
    constexpr std::string_view prefix = "file://";
    if(uri.starts_with(prefix))
        uri.remove_prefix(prefix.size());
    return percent_decode(strip_drive_separator(uri));
}

}
