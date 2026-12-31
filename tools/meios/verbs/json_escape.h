#ifndef HPP_GUARD_MEIOS_CLI_JSON_ESCAPE_H
#define HPP_GUARD_MEIOS_CLI_JSON_ESCAPE_H

#include <string>
#include <string_view>

namespace meios::cli
{

// The content of a JSON string for any bytes. RFC 8259 forbids a raw control character below U+0020 and bytes that are no
// UTF-8. DEL, U+0080 to U+009F and the line separators are escaped too, since a terminal may act on them.
std::string json_escape(std::string_view text);

}

#endif
