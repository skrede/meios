#ifndef HPP_GUARD_MEIOS_YAML_DOCUMENT_UTF8_H
#define HPP_GUARD_MEIOS_YAML_DOCUMENT_UTF8_H

#include <string>
#include <string_view>

namespace meios::detail
{

std::string well_formed_utf8(std::string_view bytes);

std::string escapes_encoded(std::string_view text);

}

#endif
