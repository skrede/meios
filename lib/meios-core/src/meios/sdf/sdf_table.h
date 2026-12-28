#ifndef HPP_GUARD_MEIOS_SDF_SDF_TABLE_H
#define HPP_GUARD_MEIOS_SDF_SDF_TABLE_H

#include <span>
#include <cstdint>
#include <string_view>

namespace meios::detail
{

enum class sdf_kind : std::uint8_t
{
    none,
    text,
    truth,
    numbers
};

enum class sdf_occurs : std::uint8_t
{
    optional,
    required,
    any,
    some,
    retired
};

struct sdf_element
{
    sdf_kind kind;
    std::string_view fallback;
    std::uint16_t first_child;
    std::uint16_t child_count;
    std::uint16_t first_attribute;
    std::uint16_t attribute_count;
    // Holds whatever its author writes, as a plugin does.
    bool open;
};

struct sdf_child
{
    std::string_view name;
    sdf_occurs occurs;
    std::uint16_t element;
};

struct sdf_attribute
{
    std::string_view name;
    sdf_kind kind;
    std::string_view fallback;
    bool required;
};

std::span<const sdf_element> sdf_elements();

std::span<const sdf_child> sdf_children();

std::span<const sdf_attribute> sdf_attributes();

const sdf_element &sdf_root();

const sdf_element &sdf_element_of(const sdf_child &child);

std::span<const sdf_child> sdf_children_of(const sdf_element &element);

std::span<const sdf_attribute> sdf_attributes_of(const sdf_element &element);

// One name means different elements under different parents, so a child is only ever found below its parent.
const sdf_child *find_sdf_child(const sdf_element &parent, std::string_view name);

const sdf_attribute *find_sdf_attribute(const sdf_element &element, std::string_view name);

}

#endif
