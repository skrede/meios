#include "sdf_table.h"

#include <span>
#include <algorithm>
#include <string_view>

namespace meios::detail
{

const sdf_element &sdf_root()
{
    return sdf_elements().front();
}

const sdf_element &sdf_element_of(const sdf_child &child)
{
    return sdf_elements()[child.element];
}

std::span<const sdf_child> sdf_children_of(const sdf_element &element)
{
    return sdf_children().subspan(element.first_child, element.child_count);
}

std::span<const sdf_attribute> sdf_attributes_of(const sdf_element &element)
{
    return sdf_attributes().subspan(element.first_attribute, element.attribute_count);
}

const sdf_child *find_sdf_child(const sdf_element &parent, std::string_view name)
{
    const std::span<const sdf_child> children = sdf_children_of(parent);
    const auto found                          = std::ranges::find(children, name, &sdf_child::name);
    return found == children.end() ? nullptr : &*found;
}

const sdf_attribute *find_sdf_attribute(const sdf_element &element, std::string_view name)
{
    const std::span<const sdf_attribute> attributes = sdf_attributes_of(element);
    const auto found                                = std::ranges::find(attributes, name, &sdf_attribute::name);
    return found == attributes.end() ? nullptr : &*found;
}

}
