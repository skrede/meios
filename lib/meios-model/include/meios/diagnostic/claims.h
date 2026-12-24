#ifndef HPP_GUARD_MEIOS_MODEL_DIAGNOSTIC_CLAIMS_H
#define HPP_GUARD_MEIOS_MODEL_DIAGNOSTIC_CLAIMS_H

#include "meios/diagnostic/completeness.h"
#include "meios/diagnostic/diagnostic_code.h"
#include "meios/diagnostic/captured_diagnostic.h"

#include <vector>

namespace meios
{

// The switch carries no catch-all arm on purpose: a diagnostic code added without a claim
// is then a -Wswitch error rather than a code that silently leaves every claim standing.
constexpr completeness cleared_by(diagnostic_code code) noexcept
{
    switch(code)
    {
        case diagnostic_code::unspecified:                  return completeness::none;
        case diagnostic_code::cannot_open:                  return completeness::parsed;
        case diagnostic_code::xml_parse_error:              return completeness::parsed;
        case diagnostic_code::non_robot_root:               return completeness::parsed;
        case diagnostic_code::invalid_topology:             return completeness::topology_valid;
        case diagnostic_code::additional_root:              return completeness::topology_valid;
        case diagnostic_code::no_root_cycle:                return completeness::topology_valid;
        case diagnostic_code::link_on_cycle:                return completeness::topology_valid;
        case diagnostic_code::undeclared_link:              return completeness::topology_valid;
        case diagnostic_code::multiple_parents:             return completeness::topology_valid;
        case diagnostic_code::unreachable_link:             return completeness::topology_valid;
        case diagnostic_code::duplicate_attribute:          return completeness::parsed;
        case diagnostic_code::additional_root_element:      return completeness::parsed;
        case diagnostic_code::trailing_content:             return completeness::parsed;
        case diagnostic_code::comment_interrupting:         return completeness::parsed;
        case diagnostic_code::undefined_material:           return completeness::deployment_complete;
        case diagnostic_code::unresolved_asset:             return completeness::deployment_complete;
        case diagnostic_code::malformed_asset_uri:          return completeness::deployment_complete;
        case diagnostic_code::lfs_pointer_asset:            return completeness::deployment_complete;
        case diagnostic_code::asset_write_failed:           return completeness::deployment_complete;
        // A refused duplicate offer is about the application's configuration, not the document: the source keeps
        // serving the first bytes, so nothing is left undeployed.
        case diagnostic_code::duplicate_asset_entry:        return completeness::none;
        case diagnostic_code::unsupported_uri_scheme:       return completeness::deployment_complete;
        case diagnostic_code::unsupported_uri_authority:    return completeness::deployment_complete;
        case diagnostic_code::uncontained_asset:            return completeness::deployment_complete;
        // The asset resolved, and the record says from where.
        case diagnostic_code::ambiguous_asset_base:         return completeness::none;
        case diagnostic_code::undefined_property:           return completeness::parsed;
        case diagnostic_code::unresolved_find:              return completeness::parsed;
        case diagnostic_code::unresolved_arg:               return completeness::parsed;
        case diagnostic_code::unresolved_env:               return completeness::parsed;
        case diagnostic_code::unknown_substitution:         return completeness::parsed;
        case diagnostic_code::unterminated_substitution:    return completeness::parsed;
        case diagnostic_code::expression_error:             return completeness::parsed;
        case diagnostic_code::unsupported_expression:       return completeness::parsed;
        case diagnostic_code::unresolved_include:           return completeness::parsed;
        // xacro includes nothing for a pattern matching nothing too, so the warning leaves every claim standing.
        case diagnostic_code::unmatched_include_glob:       return completeness::none;
        case diagnostic_code::xacro_parse_error:            return completeness::parsed;
        case diagnostic_code::xacro_structural_error:       return completeness::parsed;
        case diagnostic_code::expansion_budget_exceeded:    return completeness::parsed;
        case diagnostic_code::vector_arity:                 return completeness::parsed;
        case diagnostic_code::unknown_element:              return completeness::parsed;
        case diagnostic_code::unknown_attribute:            return completeness::parsed;
        // The ROS wiki lets a reader ignore simulation and control blocks and nearly every description carries one, so
        // clearing the parse claim for them would clear it for every real robot.
        case diagnostic_code::extension_ignored:            return completeness::none;
        case diagnostic_code::unsupported_version:          return completeness::parsed;
        // A document whose identity or reference fields fail never reached a record, so nothing downstream is claimed.
        case diagnostic_code::empty_name:                   return completeness::parsed;
        case diagnostic_code::duplicate_name:               return completeness::parsed;
        case diagnostic_code::dangling_mimic:               return completeness::parsed;
        case diagnostic_code::no_links:                     return completeness::parsed;
        // A field that could not be read, and an element dropped for a missing required part, are authored content that
        // did not reach the model.
        case diagnostic_code::invalid_number:               return completeness::parsed;
        case diagnostic_code::missing_required_field:       return completeness::parsed;
        case diagnostic_code::missing_joint_type:           return completeness::parsed;
        case diagnostic_code::unknown_joint_type:           return completeness::parsed;
        case diagnostic_code::missing_geometry:             return completeness::parsed;
        case diagnostic_code::unknown_geometry_shape:       return completeness::parsed;
        case diagnostic_code::missing_limit:                return completeness::parsed;
        // A zero axis reaches the model exactly as authored, so the warning leaves every claim standing.
        case diagnostic_code::zero_axis:                    return completeness::none;
        // Accepting either would mean reinterpreting authored content, so neither reached the model.
        case diagnostic_code::invalid_mass:                 return completeness::parsed;
        case diagnostic_code::invalid_inertia:              return completeness::parsed;
        // Content outside the supported subset, and a document or archive that cannot be read, never reached a record.
        case diagnostic_code::unsupported_element:          return completeness::parsed;
        case diagnostic_code::unsupported_construct:        return completeness::parsed;
        case diagnostic_code::plugin_refused:               return completeness::parsed;
        case diagnostic_code::malformed_pose:               return completeness::parsed;
        case diagnostic_code::frame_cycle:                  return completeness::parsed;
        case diagnostic_code::unknown_frame:                return completeness::parsed;
        case diagnostic_code::reserved_frame_name:          return completeness::parsed;
        case diagnostic_code::missing_axis:                 return completeness::parsed;
        case diagnostic_code::unbound_prefix:               return completeness::parsed;
        case diagnostic_code::duplicate_expanded_attribute: return completeness::parsed;
        case diagnostic_code::unreadable_archive:           return completeness::parsed;
        case diagnostic_code::unexpected_root:              return completeness::parsed;
        // An extension tree nested too deep, a material attribute an earlier definition already set, and a plugin are
        // dropped with a disclosure and carry nothing meios claims; data a sink has no callback for leaves the model
        // whole. None clears a claim.
        case diagnostic_code::foreign_element_dropped:      return completeness::none;
        case diagnostic_code::plugin_dropped:               return completeness::none;
        case diagnostic_code::undelivered_data:             return completeness::none;
        // Content the reader would have delivered from the element it takes was authored and never reached the model.
        case diagnostic_code::ignored_extension_dropped:    return completeness::parsed;
        // An archive entry that cannot be served is an asset that did not deploy, and a model the writer cannot express
        // is output that did not.
        case diagnostic_code::archive_entry_refused:        return completeness::deployment_complete;
        case diagnostic_code::archive_limit_exceeded:       return completeness::deployment_complete;
        case diagnostic_code::unwritable_model:             return completeness::deployment_complete;
        case diagnostic_code::unwritable_joint_kind:        return completeness::deployment_complete;
    }
    return completeness::none;
}

inline completeness claims_from(const std::vector<captured_diagnostic> &records)
{
    completeness claims = all_claims;
    for(const captured_diagnostic &record : records)
        claims &= ~cleared_by(record.code);
    return claims;
}

}

#endif
