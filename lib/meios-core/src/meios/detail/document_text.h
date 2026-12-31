#ifndef HPP_GUARD_MEIOS_DETAIL_DOCUMENT_TEXT_H
#define HPP_GUARD_MEIOS_DETAIL_DOCUMENT_TEXT_H

#include <string>
#include <optional>
#include <string_view>

namespace meios::detail
{

inline constexpr std::string_view utf8_mark = "\xEF\xBB\xBF";

// The text of a document in UTF-16, UTF-32 or Latin-1 as pugixml reads it, in UTF-8. pugixml counts the offsets of its nodes in
// such a text and not in the bytes of the file. It begins with a byte-order mark, so that nothing goes by the encoding that the
// document still declares. Nothing for a document that is in UTF-8 already.
std::optional<std::string> converted_document(std::string_view bytes);

// What a parser said of a document, or that the document is a zip archive.
std::string parse_failure(std::string_view bytes, std::string_view description);

}

#endif
