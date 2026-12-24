#ifndef HPP_GUARD_MEIOS_MODEL_DIAGNOSTIC_DIAGNOSTIC_CODE_H
#define HPP_GUARD_MEIOS_MODEL_DIAGNOSTIC_DIAGNOSTIC_CODE_H

#include <string_view>

namespace meios
{

enum class diagnostic_code
{
    unspecified,
    cannot_open,
    xml_parse_error,
    non_robot_root,
    invalid_topology,
    additional_root,
    no_root_cycle,
    link_on_cycle,
    undeclared_link,
    multiple_parents,
    unreachable_link,
    duplicate_attribute,
    additional_root_element,
    trailing_content,
    comment_interrupting,
    undefined_material,
    unresolved_asset,
    malformed_asset_uri,
    lfs_pointer_asset,
    asset_write_failed,
    duplicate_asset_entry,
    unsupported_uri_scheme,
    unsupported_uri_authority,
    uncontained_asset,
    undefined_property,
    unresolved_find,
    unresolved_arg,
    unresolved_env,
    unknown_substitution,
    unterminated_substitution,
    expression_error,
    unsupported_expression,
    unresolved_include,
    xacro_parse_error,
    xacro_structural_error,
    expansion_budget_exceeded,
    vector_arity,
    unknown_element,
    unknown_attribute,
    extension_ignored,
    unsupported_version,
    empty_name,
    duplicate_name,
    dangling_mimic,
    no_links,
    invalid_number,
    missing_required_field,
    missing_joint_type,
    unknown_joint_type,
    missing_geometry,
    unknown_geometry_shape,
    missing_limit,
    zero_axis,
    invalid_mass,
    invalid_inertia,
    unmatched_include_glob,
    unsupported_element,
    foreign_element_dropped,
    unsupported_construct,
    plugin_refused,
    plugin_dropped,
    malformed_pose,
    frame_cycle,
    unknown_frame,
    reserved_frame_name,
    missing_axis,
    unbound_prefix,
    duplicate_expanded_attribute,
    archive_entry_refused,
    archive_limit_exceeded,
    unreadable_archive,
    unwritable_model,
    unwritable_joint_kind,
    undelivered_data,
    unexpected_root,
    ignored_extension_dropped,
    ambiguous_asset_base,
};

constexpr std::string_view to_string(diagnostic_code code) noexcept
{
    switch(code)
    {
        case diagnostic_code::unspecified:                  return "unspecified";
        case diagnostic_code::cannot_open:                  return "cannot_open";
        case diagnostic_code::xml_parse_error:              return "xml_parse_error";
        case diagnostic_code::non_robot_root:               return "non_robot_root";
        case diagnostic_code::invalid_topology:             return "invalid_topology";
        case diagnostic_code::additional_root:              return "additional_root";
        case diagnostic_code::no_root_cycle:                return "no_root_cycle";
        case diagnostic_code::link_on_cycle:                return "link_on_cycle";
        case diagnostic_code::undeclared_link:              return "undeclared_link";
        case diagnostic_code::multiple_parents:             return "multiple_parents";
        case diagnostic_code::unreachable_link:             return "unreachable_link";
        case diagnostic_code::duplicate_attribute:          return "duplicate_attribute";
        case diagnostic_code::additional_root_element:      return "additional_root_element";
        case diagnostic_code::trailing_content:             return "trailing_content";
        case diagnostic_code::comment_interrupting:         return "comment_interrupting";
        case diagnostic_code::undefined_material:           return "undefined_material";
        case diagnostic_code::unresolved_asset:             return "unresolved_asset";
        case diagnostic_code::malformed_asset_uri:          return "malformed_asset_uri";
        case diagnostic_code::lfs_pointer_asset:            return "lfs_pointer_asset";
        case diagnostic_code::asset_write_failed:           return "asset_write_failed";
        case diagnostic_code::duplicate_asset_entry:        return "duplicate_asset_entry";
        case diagnostic_code::unsupported_uri_scheme:       return "unsupported_uri_scheme";
        case diagnostic_code::unsupported_uri_authority:    return "unsupported_uri_authority";
        case diagnostic_code::uncontained_asset:            return "uncontained_asset";
        case diagnostic_code::undefined_property:           return "undefined_property";
        case diagnostic_code::unresolved_find:              return "unresolved_find";
        case diagnostic_code::unresolved_arg:               return "unresolved_arg";
        case diagnostic_code::unresolved_env:               return "unresolved_env";
        case diagnostic_code::unknown_substitution:         return "unknown_substitution";
        case diagnostic_code::unterminated_substitution:    return "unterminated_substitution";
        case diagnostic_code::expression_error:             return "expression_error";
        case diagnostic_code::unsupported_expression:       return "unsupported_expression";
        case diagnostic_code::unresolved_include:           return "unresolved_include";
        case diagnostic_code::xacro_parse_error:            return "xacro_parse_error";
        case diagnostic_code::xacro_structural_error:       return "xacro_structural_error";
        case diagnostic_code::expansion_budget_exceeded:    return "expansion_budget_exceeded";
        case diagnostic_code::vector_arity:                 return "vector_arity";
        case diagnostic_code::unknown_element:              return "unknown_element";
        case diagnostic_code::unknown_attribute:            return "unknown_attribute";
        case diagnostic_code::extension_ignored:            return "extension_ignored";
        case diagnostic_code::unsupported_version:          return "unsupported_version";
        case diagnostic_code::empty_name:                   return "empty_name";
        case diagnostic_code::duplicate_name:               return "duplicate_name";
        case diagnostic_code::dangling_mimic:               return "dangling_mimic";
        case diagnostic_code::no_links:                     return "no_links";
        case diagnostic_code::invalid_number:               return "invalid_number";
        case diagnostic_code::missing_required_field:       return "missing_required_field";
        case diagnostic_code::missing_joint_type:           return "missing_joint_type";
        case diagnostic_code::unknown_joint_type:           return "unknown_joint_type";
        case diagnostic_code::missing_geometry:             return "missing_geometry";
        case diagnostic_code::unknown_geometry_shape:       return "unknown_geometry_shape";
        case diagnostic_code::missing_limit:                return "missing_limit";
        case diagnostic_code::zero_axis:                    return "zero_axis";
        case diagnostic_code::invalid_mass:                 return "invalid_mass";
        case diagnostic_code::invalid_inertia:              return "invalid_inertia";
        case diagnostic_code::unmatched_include_glob:       return "unmatched_include_glob";
        case diagnostic_code::unsupported_element:          return "unsupported_element";
        case diagnostic_code::foreign_element_dropped:      return "foreign_element_dropped";
        case diagnostic_code::unsupported_construct:        return "unsupported_construct";
        case diagnostic_code::plugin_refused:               return "plugin_refused";
        case diagnostic_code::plugin_dropped:               return "plugin_dropped";
        case diagnostic_code::malformed_pose:               return "malformed_pose";
        case diagnostic_code::frame_cycle:                  return "frame_cycle";
        case diagnostic_code::unknown_frame:                return "unknown_frame";
        case diagnostic_code::reserved_frame_name:          return "reserved_frame_name";
        case diagnostic_code::missing_axis:                 return "missing_axis";
        case diagnostic_code::unbound_prefix:               return "unbound_prefix";
        case diagnostic_code::duplicate_expanded_attribute: return "duplicate_expanded_attribute";
        case diagnostic_code::archive_entry_refused:        return "archive_entry_refused";
        case diagnostic_code::archive_limit_exceeded:       return "archive_limit_exceeded";
        case diagnostic_code::unreadable_archive:           return "unreadable_archive";
        case diagnostic_code::unwritable_model:             return "unwritable_model";
        case diagnostic_code::unwritable_joint_kind:        return "unwritable_joint_kind";
        case diagnostic_code::undelivered_data:             return "undelivered_data";
        case diagnostic_code::unexpected_root:              return "unexpected_root";
        case diagnostic_code::ignored_extension_dropped:    return "ignored_extension_dropped";
        case diagnostic_code::ambiguous_asset_base:         return "ambiguous_asset_base";
    }
    return "unknown";
}

}

#endif
