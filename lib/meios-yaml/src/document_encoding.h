#ifndef HPP_GUARD_MEIOS_YAML_DOCUMENT_ENCODING_H
#define HPP_GUARD_MEIOS_YAML_DOCUMENT_ENCODING_H

#include <string>
#include <string_view>

namespace meios::detail
{

struct document_text
{
    std::string utf8;
    bool transcoded;
};

document_text utf8_text(std::string_view bytes);

std::string parser_input(const document_text &text);

}

#endif
