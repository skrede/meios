#include <meios/model.h>
#include <meios/bundle.h>

#include <cstddef>
#include <string_view>

namespace
{

std::string_view joint_kind_text(meios::joint_kind value)
{
    switch(value)
    {
        case meios::joint_kind::fixed: return "fixed";
        case meios::joint_kind::revolute: return "revolute";
        case meios::joint_kind::continuous: return "continuous";
        case meios::joint_kind::prismatic: return "prismatic";
        case meios::joint_kind::floating: return "floating";
        case meios::joint_kind::planar: return "planar";
        // A later release's enumerators are listed in the hook files, so the only failures a strict build may show are
        // the ones the changelog announces.
#ifdef MEIOS_FROZEN_ANNOUNCED_JOINT_KINDS
#include MEIOS_FROZEN_ANNOUNCED_JOINT_KINDS
#endif
    }
    return "unknown";
}

std::string_view emit_status_text(meios::emit_status value)
{
    switch(value)
    {
        case meios::emit_status::ok: return "ok";
        case meios::emit_status::xml_unencodable: return "xml_unencodable";
        case meios::emit_status::malformed_reference: return "malformed_reference";
        case meios::emit_status::package_collision: return "package_collision";
        case meios::emit_status::io_error: return "io_error";
#ifdef MEIOS_FROZEN_ANNOUNCED_EMIT_STATUSES
#include MEIOS_FROZEN_ANNOUNCED_EMIT_STATUSES
#endif
    }
    return "unknown";
}

std::string_view diagnostic_code_text(meios::diagnostic_code value)
{
    switch(value)
    {
        case meios::diagnostic_code::unspecified: return "unspecified";
        case meios::diagnostic_code::cannot_open: return "cannot_open";
        case meios::diagnostic_code::xml_parse_error: return "xml_parse_error";
        case meios::diagnostic_code::non_robot_root: return "non_robot_root";
        case meios::diagnostic_code::invalid_topology: return "invalid_topology";
        case meios::diagnostic_code::additional_root: return "additional_root";
        case meios::diagnostic_code::no_root_cycle: return "no_root_cycle";
        case meios::diagnostic_code::link_on_cycle: return "link_on_cycle";
        case meios::diagnostic_code::undeclared_link: return "undeclared_link";
        case meios::diagnostic_code::multiple_parents: return "multiple_parents";
        case meios::diagnostic_code::unreachable_link: return "unreachable_link";
        case meios::diagnostic_code::duplicate_attribute: return "duplicate_attribute";
        case meios::diagnostic_code::additional_root_element: return "additional_root_element";
        case meios::diagnostic_code::trailing_content: return "trailing_content";
        case meios::diagnostic_code::comment_interrupting: return "comment_interrupting";
        case meios::diagnostic_code::undefined_material: return "undefined_material";
        case meios::diagnostic_code::unresolved_asset: return "unresolved_asset";
        case meios::diagnostic_code::malformed_asset_uri: return "malformed_asset_uri";
        case meios::diagnostic_code::lfs_pointer_asset: return "lfs_pointer_asset";
        case meios::diagnostic_code::asset_write_failed: return "asset_write_failed";
        case meios::diagnostic_code::duplicate_asset_entry: return "duplicate_asset_entry";
        case meios::diagnostic_code::unsupported_uri_scheme: return "unsupported_uri_scheme";
        case meios::diagnostic_code::unsupported_uri_authority: return "unsupported_uri_authority";
        case meios::diagnostic_code::uncontained_asset: return "uncontained_asset";
        case meios::diagnostic_code::undefined_property: return "undefined_property";
        case meios::diagnostic_code::unresolved_find: return "unresolved_find";
        case meios::diagnostic_code::unresolved_arg: return "unresolved_arg";
        case meios::diagnostic_code::unresolved_env: return "unresolved_env";
        case meios::diagnostic_code::unknown_substitution: return "unknown_substitution";
        case meios::diagnostic_code::unterminated_substitution: return "unterminated_substitution";
        case meios::diagnostic_code::expression_error: return "expression_error";
        case meios::diagnostic_code::unsupported_expression: return "unsupported_expression";
        case meios::diagnostic_code::unresolved_include: return "unresolved_include";
        case meios::diagnostic_code::xacro_parse_error: return "xacro_parse_error";
        case meios::diagnostic_code::xacro_structural_error: return "xacro_structural_error";
        case meios::diagnostic_code::expansion_budget_exceeded: return "expansion_budget_exceeded";
        case meios::diagnostic_code::vector_arity: return "vector_arity";
        case meios::diagnostic_code::unknown_element: return "unknown_element";
        case meios::diagnostic_code::unknown_attribute: return "unknown_attribute";
        case meios::diagnostic_code::extension_ignored: return "extension_ignored";
        case meios::diagnostic_code::unsupported_version: return "unsupported_version";
        case meios::diagnostic_code::empty_name: return "empty_name";
        case meios::diagnostic_code::duplicate_name: return "duplicate_name";
        case meios::diagnostic_code::dangling_mimic: return "dangling_mimic";
        case meios::diagnostic_code::no_links: return "no_links";
        case meios::diagnostic_code::invalid_number: return "invalid_number";
        case meios::diagnostic_code::missing_required_field: return "missing_required_field";
        case meios::diagnostic_code::missing_joint_type: return "missing_joint_type";
        case meios::diagnostic_code::unknown_joint_type: return "unknown_joint_type";
        case meios::diagnostic_code::missing_geometry: return "missing_geometry";
        case meios::diagnostic_code::unknown_geometry_shape: return "unknown_geometry_shape";
        case meios::diagnostic_code::missing_limit: return "missing_limit";
        case meios::diagnostic_code::zero_axis: return "zero_axis";
        case meios::diagnostic_code::invalid_mass: return "invalid_mass";
        case meios::diagnostic_code::invalid_inertia: return "invalid_inertia";
        case meios::diagnostic_code::unmatched_include_glob: return "unmatched_include_glob";
#ifdef MEIOS_FROZEN_ANNOUNCED_CODES
#include MEIOS_FROZEN_ANNOUNCED_CODES
#endif
    }
    return "unknown";
}

}

std::size_t frozen_switch_texts(meios::joint_kind kind, meios::diagnostic_code code, meios::emit_status status)
{
    return joint_kind_text(kind).size() + diagnostic_code_text(code).size() + emit_status_text(status).size();
}
