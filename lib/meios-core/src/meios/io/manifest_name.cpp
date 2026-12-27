#include "meios/io/manifest_name.h"

#include <pugixml.hpp>

#include <cctype>
#include <string>
#include <string_view>

namespace meios::detail
{

namespace
{

bool is_space(char c)
{
    return std::isspace(static_cast<unsigned char>(c)) != 0;
}

std::string trimmed(std::string_view text)
{
    while(!text.empty() && is_space(text.front()))
        text.remove_prefix(1);
    while(!text.empty() && is_space(text.back()))
        text.remove_suffix(1);
    return std::string(text);
}

}

expected<std::string, manifest_fault> manifest_name(std::string_view bytes)
{
    pugi::xml_document doc;
    if(!doc.load_buffer(bytes.data(), bytes.size()))
        return unexpected<manifest_fault>(manifest_fault::unparsed);
    std::string name = trimmed(doc.document_element().child("name").text().as_string());
    if(name.empty())
        return unexpected<manifest_fault>(manifest_fault::nameless);
    return name;
}

}
