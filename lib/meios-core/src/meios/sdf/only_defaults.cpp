#include "classify.h"

#include "meios/urdf/urdf_detail.h"

#include "meios/xacro/xml_name.h"
#include "meios/xacro/detail/numeric.h"

#include "meios/detail/xml_namespace.h"
#include "meios/detail/foreign_capture.h"

#include <pugixml.hpp>

#include <string>
#include <vector>
#include <optional>
#include <algorithm>
#include <functional>
#include <string_view>

namespace meios::detail
{

namespace
{

struct placed_element
{
    pugi::xml_node element;
    std::reference_wrapper<const sdf_child> place;
};

std::string_view without_plus(std::string_view token)
{
    const bool plus = token.starts_with('+') && !token.starts_with("+-") && !token.starts_with("++");
    return token.substr(plus ? 1 : 0);
}

std::optional<bool> sdf_truth(std::string_view text)
{
    std::string lower(text);
    std::ranges::transform(lower, lower.begin(), [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; });
    if(lower == "true" || lower == "1")
        return true;
    return lower == "false" || lower == "0" ? std::optional<bool>(false) : std::nullopt;
}

// A default namespace does not count: it is ignored with a warning of its own wherever it stands.
bool attributes_say_nothing(pugi::xml_node element, const sdf_element &row)
{
    return std::ranges::all_of(element.attributes(),
                               [&](pugi::xml_attribute attr)
                               {
                                   const std::string_view name = attr.name();
                                   if(is_declaration(name))
                                       return name == "xmlns" || classify_declaration(name, attr.value()) == declaration_fault::none;
                                   const sdf_attribute *known = find_sdf_attribute(row, name);
                                   return known != nullptr && writes_sdf_default(known->kind, known->fallback, attr.value());
                               });
}

// A link's value wins over its model's, as the specification's model.sdf says of the two, so there a default is a statement.
bool overrides_model(pugi::xml_node element)
{
    const std::string_view name = element.name();
    return element.parent().name() == std::string_view("link") && (name == "self_collide" || name == "enable_wind");
}

// An element that may stand any number of times says something by standing there. A plugin is one of them.
bool says_nothing_itself(const placed_element &at)
{
    const sdf_occurs occurs = at.place.get().occurs;
    if(occurs == sdf_occurs::any || occurs == sdf_occurs::some || overrides_model(at.element))
        return false;
    const sdf_element &row = sdf_element_of(at.place);
    return !splits_sdf_text(at.element) && writes_sdf_default(row.kind, row.fallback, element_text(at.element)) && attributes_say_nothing(at.element, row);
}

}

std::optional<std::vector<double>> sdf_numbers(std::string_view text)
{
    std::vector<double> numbers;
    for(std::string_view token = next_token(text); !token.empty(); token = next_token(text))
    {
        bool parsed = false;
        numbers.push_back(parse_double(without_plus(token), parsed));
        if(!parsed)
            return std::nullopt;
    }
    return numbers;
}

bool writes_sdf_default(sdf_kind kind, std::string_view fallback, std::string_view written)
{
    const std::string_view value = trim_xml_space(written);
    if(value.empty())
        return true;
    switch(kind)
    {
        case sdf_kind::none:
            return false;
        case sdf_kind::text:
            return value == trim_xml_space(fallback);
        case sdf_kind::truth:
            {
                const std::optional<bool> read = sdf_truth(value);
                return read && read == sdf_truth(fallback);
            }
        case sdf_kind::numbers:
            {
                const std::optional<std::vector<double>> read = sdf_numbers(value);
                return read && read == sdf_numbers(fallback);
            }
    }
    return false;
}

bool writes_only_sdf_defaults(pugi::xml_node element, const sdf_child &place)
{
    std::vector<placed_element> open{{element, place}};
    while(!open.empty())
    {
        const placed_element at = open.back();
        open.pop_back();
        if(!says_nothing_itself(at))
            return false;
        for(pugi::xml_node child : at.element.children())
        {
            if(child.type() != pugi::node_element)
                continue;
            const sdf_child *listed = find_sdf_child(sdf_element_of(at.place), child.name());
            if(listed == nullptr)
                return false;
            open.push_back({child, *listed});
        }
    }
    return true;
}

}
