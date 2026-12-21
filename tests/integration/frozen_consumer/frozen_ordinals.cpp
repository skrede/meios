#include <meios/model.h>
#include <meios/bundle.h>

#include <array>
#include <cstddef>

namespace
{

template <typename Enum, std::size_t Count>
constexpr bool in_order(const std::array<Enum, Count> &listed)
{
    for(std::size_t ordinal = 0; ordinal < Count; ++ordinal)
        if(static_cast<std::size_t>(listed[ordinal]) != ordinal)
            return false;
    return true;
}

constexpr std::array<meios::joint_kind, 6> joint_kinds()
{
    using enum meios::joint_kind;
    return { fixed, revolute, continuous, prismatic, floating, planar };
}

constexpr std::array<meios::emit_status, 5> emit_statuses()
{
    using enum meios::emit_status;
    return { ok, xml_unencodable, malformed_reference, package_collision, io_error };
}

constexpr std::array<meios::diagnostic_code, 56> diagnostic_codes()
{
    using enum meios::diagnostic_code;
    return { unspecified, cannot_open, xml_parse_error, non_robot_root, invalid_topology, additional_root,
             no_root_cycle, link_on_cycle, undeclared_link, multiple_parents, unreachable_link, duplicate_attribute,
             additional_root_element, trailing_content, comment_interrupting, undefined_material, unresolved_asset,
             malformed_asset_uri, lfs_pointer_asset, asset_write_failed, duplicate_asset_entry,
             unsupported_uri_scheme, unsupported_uri_authority, uncontained_asset, undefined_property,
             unresolved_find, unresolved_arg, unresolved_env, unknown_substitution, unterminated_substitution,
             expression_error, unsupported_expression, unresolved_include, xacro_parse_error, xacro_structural_error,
             expansion_budget_exceeded, vector_arity, unknown_element, unknown_attribute, extension_ignored,
             unsupported_version, empty_name, duplicate_name, dangling_mimic, no_links, invalid_number,
             missing_required_field, missing_joint_type, unknown_joint_type, missing_geometry, unknown_geometry_shape,
             missing_limit, zero_axis, invalid_mass, invalid_inertia, unmatched_include_glob };
}

static_assert(in_order(joint_kinds()));
static_assert(in_order(emit_statuses()));
static_assert(in_order(diagnostic_codes()));

}
