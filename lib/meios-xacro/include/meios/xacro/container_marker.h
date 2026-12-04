#ifndef HPP_GUARD_MEIOS_XACRO_CONTAINER_MARKER_H
#define HPP_GUARD_MEIOS_XACRO_CONTAINER_MARKER_H

#include <array>

namespace meios::detail
{

// Delimits a container stringified across a xacro:property boundary so it round-trips. XML 1.0 forbids both
// (www.w3.org/TR/xml/#charsets) and every output seam strips them; \x00 cannot join, as emit ends in
// set_value(text.c_str()), which truncates there.
inline constexpr char plain_container_marker = '\x01';
inline constexpr char yaml_container_marker  = '\x02';

inline constexpr std::array<char, 2> container_markers{ plain_container_marker,
                                                        yaml_container_marker };

}

#endif
