#ifndef HPP_GUARD_MEIOS_XACRO_DETAIL_TIMESTAMP_H
#define HPP_GUARD_MEIOS_XACRO_DETAIL_TIMESTAMP_H

#include <string>
#include <cstdint>
#include <type_traits>

namespace meios::detail
{

// A date without a time of day and a datetime with one, as Python's datetime.date and datetime.datetime; a datetime
// with an offset is aware, one without it naive.
struct timestamp
{
    std::int32_t year;
    std::uint8_t month;
    std::uint8_t day;
    bool has_time;
    std::uint8_t hour;
    std::uint8_t minute;
    std::uint8_t second;
    std::int32_t microsecond;
    bool has_offset;
    std::int16_t offset_minutes;

    bool operator==(const timestamp &other) const = default;
};

static_assert(std::is_trivially_copyable_v<timestamp> && sizeof(timestamp) <= sizeof(std::string));

}

#endif
