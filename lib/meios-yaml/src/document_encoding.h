#ifndef HPP_GUARD_MEIOS_YAML_DOCUMENT_ENCODING_H
#define HPP_GUARD_MEIOS_YAML_DOCUMENT_ENCODING_H

#include <string>
#include <string_view>

namespace meios::detail
{

std::string utf8_text(std::string_view bytes);

std::string parser_input(std::string_view text);

std::string line_breaks_read(std::string_view text);

}

#endif
