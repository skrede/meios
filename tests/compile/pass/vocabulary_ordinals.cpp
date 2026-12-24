#include <meios/model.h>

#include <meios/bundle/result.h>

#include <cstdint>

static_assert(static_cast<std::int32_t>(meios::joint_kind::planar) == 5);
static_assert(static_cast<std::int32_t>(meios::joint_kind::ball) == 6);

static_assert(static_cast<std::int32_t>(meios::emit_status::io_error) == 4);
static_assert(static_cast<std::int32_t>(meios::emit_status::unwritable) == 5);

static_assert(static_cast<std::int32_t>(meios::diagnostic_code::unmatched_include_glob) == 55);
static_assert(static_cast<std::int32_t>(meios::diagnostic_code::unsupported_element) == 56);
static_assert(static_cast<std::int32_t>(meios::diagnostic_code::foreign_element_dropped) == 57);
static_assert(static_cast<std::int32_t>(meios::diagnostic_code::unsupported_construct) == 58);
static_assert(static_cast<std::int32_t>(meios::diagnostic_code::plugin_refused) == 59);
static_assert(static_cast<std::int32_t>(meios::diagnostic_code::plugin_dropped) == 60);
static_assert(static_cast<std::int32_t>(meios::diagnostic_code::malformed_pose) == 61);
static_assert(static_cast<std::int32_t>(meios::diagnostic_code::frame_cycle) == 62);
static_assert(static_cast<std::int32_t>(meios::diagnostic_code::unknown_frame) == 63);
static_assert(static_cast<std::int32_t>(meios::diagnostic_code::reserved_frame_name) == 64);
static_assert(static_cast<std::int32_t>(meios::diagnostic_code::missing_axis) == 65);
static_assert(static_cast<std::int32_t>(meios::diagnostic_code::unbound_prefix) == 66);
static_assert(static_cast<std::int32_t>(meios::diagnostic_code::duplicate_expanded_attribute) == 67);
static_assert(static_cast<std::int32_t>(meios::diagnostic_code::archive_entry_refused) == 68);
static_assert(static_cast<std::int32_t>(meios::diagnostic_code::archive_limit_exceeded) == 69);
static_assert(static_cast<std::int32_t>(meios::diagnostic_code::unreadable_archive) == 70);
static_assert(static_cast<std::int32_t>(meios::diagnostic_code::unwritable_model) == 71);
static_assert(static_cast<std::int32_t>(meios::diagnostic_code::unwritable_joint_kind) == 72);
static_assert(static_cast<std::int32_t>(meios::diagnostic_code::undelivered_data) == 73);
static_assert(static_cast<std::int32_t>(meios::diagnostic_code::unexpected_root) == 74);
static_assert(static_cast<std::int32_t>(meios::diagnostic_code::ignored_extension_dropped) == 75);
static_assert(static_cast<std::int32_t>(meios::diagnostic_code::ambiguous_asset_base) == 76);
