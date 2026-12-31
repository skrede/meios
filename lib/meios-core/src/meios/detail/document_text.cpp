#include "document_text.h"

#include "meios/detail/utf8.h"
#include "meios/detail/wide_text.h"

#include <string>
#include <cstdint>
#include <optional>
#include <algorithm>
#include <string_view>

namespace meios::detail
{

namespace
{

using namespace std::string_view_literals;

struct opening
{
    std::string_view bytes;
    text_layout layout;
};

// The order and the cases of pugixml's own guess, which follows XML 1.0, appendix F.1.
constexpr opening openings[] = {{"\0\0\xFE\xFF"sv, {4, false, 4}}, {"\xFF\xFE\0\0"sv, {4, true, 4}}, {"\xFE\xFF"sv, {2, false, 2}}, {"\xFF\xFE"sv, {2, true, 2}},
                                {"\0\0\0<"sv, {4, false, 0}},      {"<\0\0\0"sv, {4, true, 0}},      {"\0<"sv, {2, false, 0}},      {"<\0"sv, {2, true, 0}}};

void drop_spaces(std::string_view &text)
{
    text.remove_prefix(std::min(text.find_first_not_of(" \t\r\n"), text.size()));
}

std::string lowered(std::string_view text)
{
    std::string out(text);
    std::ranges::transform(out, out.begin(), [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; });
    return out;
}

// The name between the quotation marks of an XML declaration's encoding.
std::string declared_encoding(std::string_view bytes)
{
    if(!bytes.starts_with("<?xml") || bytes.substr(5, 1).find_first_of(" \t\r\n") != 0)
        return {};
    std::string_view rest = bytes.substr(0, bytes.find('?', 6));
    rest.remove_prefix(std::min(rest.find("en", 6), rest.size()));
    if(!rest.starts_with("encoding"))
        return {};
    rest.remove_prefix(8);
    drop_spaces(rest);
    if(!rest.starts_with('='))
        return {};
    rest.remove_prefix(1);
    drop_spaces(rest);
    const std::size_t end = rest.empty() || (rest[0] != '"' && rest[0] != '\'') ? std::string_view::npos : rest.find(rest[0], 1);
    return end == std::string_view::npos ? std::string() : lowered(rest.substr(1, end - 1));
}

std::string utf8_of_latin1(std::string_view bytes)
{
    std::string out;
    for(const char one : bytes)
        append_utf8(out, static_cast<std::uint8_t>(one));
    return out;
}

}

std::optional<std::string> converted_document(std::string_view bytes)
{
    if(bytes.size() < 4)
        return std::nullopt;
    for(const opening &one : openings)
        if(bytes.starts_with(one.bytes))
            return std::string(utf8_mark) + utf8_of(bytes, one.layout);
    const std::string encoding = declared_encoding(bytes);
    if(encoding == "iso-8859-1" || encoding == "latin1")
        return std::string(utf8_mark) + utf8_of_latin1(bytes);
    return std::nullopt;
}

std::string parse_failure(std::string_view bytes, std::string_view description)
{
    if(bytes.starts_with("PK\3\4") || bytes.starts_with("PK\5\6"))
        return "the document is a zip archive; unpack it, or put it into the source stack as a zip_source and name a document in it";
    return std::string(description);
}

}
