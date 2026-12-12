#ifndef HPP_GUARD_MEIOS_XACRO_CONTAINER_MARKER_H
#define HPP_GUARD_MEIOS_XACRO_CONTAINER_MARKER_H

#include <array>
#include <limits>
#include <optional>
#include <string_view>

namespace meios::detail
{

// Delimits a container stringified across a xacro:property boundary so it round-trips; the null marker stands alone for
// a null result, which binds as null and is written as None, and the non-finite marker leads the spelling of an infinity
// or NaN, which binds as a real and is written as its spelling. XML 1.0 forbids all four (www.w3.org/TR/xml/#charsets)
// and every output seam strips them; \x00 cannot join, as emit ends in set_value(text.c_str()), which truncates there.
inline constexpr char plain_container_marker = '\x01';
inline constexpr char yaml_container_marker  = '\x02';
inline constexpr char null_marker            = '\x03';
inline constexpr char nonfinite_marker       = '\x04';

inline constexpr std::array<char, 4> container_markers{ plain_container_marker,
                                                        yaml_container_marker,
                                                        null_marker,
                                                        nonfinite_marker };

inline bool marks_null(std::string_view text)
{
    return text.size() == 1 && text.front() == null_marker;
}

inline bool marks_nonfinite(std::string_view text)
{
    if(text.empty() || text.front() != nonfinite_marker)
        return false;
    const std::string_view spelling = text.substr(1);
    return spelling == "inf" || spelling == "-inf" || spelling == "nan";
}

inline double nonfinite_real(std::string_view marked)
{
    if(marked.substr(1) == "nan")
        return std::numeric_limits<double>::quiet_NaN();
    const double infinity = std::numeric_limits<double>::infinity();
    return marked.substr(1) == "-inf" ? -infinity : infinity;
}

// The four empty displays are what Python's str writes for an empty list, tuple, dict and set, and the YAML wrappers
// inherit them. One container's display holds no marker byte, as repr escapes control characters, so a display that
// holds one joins several spans.
inline std::optional<bool> marked_container_truth(std::string_view text)
{
    if(text.size() < 2 || text.front() != text.back())
        return std::nullopt;
    if(text.front() != plain_container_marker && text.front() != yaml_container_marker)
        return std::nullopt;
    const std::string_view display = text.substr(1, text.size() - 2);
    if(display.find_first_of(std::string_view(container_markers.data(), container_markers.size())) != std::string_view::npos)
        return std::nullopt;
    return display != "[]" && display != "()" && display != "{}" && display != "set()";
}

}

#endif
