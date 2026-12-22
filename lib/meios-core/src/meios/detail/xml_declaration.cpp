#include "xml_namespace.h"

#include <string_view>

namespace meios::detail
{

namespace
{

declaration_fault classify_default(std::string_view uri)
{
    if(uri == xml_namespace_uri)
        return declaration_fault::xml_uri_taken;
    if(uri == xmlns_namespace_uri)
        return declaration_fault::xmlns_uri_bound;
    return declaration_fault::none;
}

}

bool is_declaration(std::string_view attribute)
{
    return attribute == "xmlns" || attribute.starts_with("xmlns:");
}

declaration_fault classify_declaration(std::string_view attribute, std::string_view uri)
{
    if(attribute == "xmlns")
        return classify_default(uri);
    const std::string_view prefix = attribute.substr(6);
    if(!is_ncname(prefix))
        return declaration_fault::malformed;
    if(prefix == "xmlns")
        return declaration_fault::xmlns_declared;
    if(prefix == "xml")
        return uri == xml_namespace_uri ? declaration_fault::none : declaration_fault::xml_rebound;
    if(uri.empty())
        return declaration_fault::undeclared_prefix;
    return classify_default(uri);
}

std::string_view declaration_rule(declaration_fault fault)
{
    switch(fault)
    {
        case declaration_fault::none:
            return {};
        case declaration_fault::undeclared_prefix:
            return "a prefix cannot be bound to the empty namespace";
        case declaration_fault::xml_rebound:
            return "the prefix 'xml' is bound to the XML namespace only";
        case declaration_fault::xml_uri_taken:
            return "only the prefix 'xml' is bound to the XML namespace";
        case declaration_fault::xmlns_declared:
            return "the prefix 'xmlns' cannot be declared";
        case declaration_fault::xmlns_uri_bound:
            return "nothing is bound to the xmlns namespace";
        case declaration_fault::malformed:
            return "the declared prefix is not a well-formed name";
    }
    return {};
}

}
