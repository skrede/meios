#ifndef HPP_GUARD_MEIOS_XACRO_DETAIL_TIMESTAMP_TEXT_H
#define HPP_GUARD_MEIOS_XACRO_DETAIL_TIMESTAMP_TEXT_H

#include "meios/xacro/detail/timestamp.h"

#include <string>
#include <cstddef>
#include <cstdint>

namespace meios::detail
{

// The forms of Python's datetime.date and datetime.datetime __str__ and __repr__
// (docs.python.org/3/library/datetime.html), the offset written by datetime.timezone.
inline std::string stamp_field(std::int32_t number, std::size_t width)
{
    const std::string digits = std::to_string(number);
    return std::string(width > digits.size() ? width - digits.size() : 0, '0') + digits;
}

inline std::string stamp_offset(std::int16_t minutes)
{
    const std::int32_t size = minutes < 0 ? -minutes : minutes;
    return (minutes < 0 ? "-" : "+") + stamp_field(size / 60, 2) + ':' + stamp_field(size % 60, 2);
}

inline std::string stamp_zone(std::int16_t minutes)
{
    const std::int32_t seconds = minutes * 60;
    if(seconds == 0)
        return "datetime.timezone.utc";
    if(seconds > 0)
        return "datetime.timezone(datetime.timedelta(seconds=" + std::to_string(seconds) + "))";
    return "datetime.timezone(datetime.timedelta(days=-1, seconds=" + std::to_string(86'400 + seconds) + "))";
}

inline std::string str_text(const timestamp &stamp)
{
    const std::string date = stamp_field(stamp.year, 4) + '-' + stamp_field(stamp.month, 2) + '-' + stamp_field(stamp.day, 2);
    if(!stamp.has_time)
        return date;
    std::string text = date + ' ' + stamp_field(stamp.hour, 2) + ':' + stamp_field(stamp.minute, 2) + ':' + stamp_field(stamp.second, 2);
    if(stamp.microsecond != 0)
        text += '.' + stamp_field(stamp.microsecond, 6);
    return stamp.has_offset ? text + stamp_offset(stamp.offset_minutes) : text;
}

inline std::string repr_text(const timestamp &stamp)
{
    std::string fields = std::to_string(stamp.year) + ", " + std::to_string(stamp.month) + ", " + std::to_string(stamp.day);
    if(!stamp.has_time)
        return "datetime.date(" + fields + ')';
    fields += ", " + std::to_string(stamp.hour) + ", " + std::to_string(stamp.minute);
    if(stamp.second != 0 || stamp.microsecond != 0)
        fields += ", " + std::to_string(stamp.second);
    if(stamp.microsecond != 0)
        fields += ", " + std::to_string(stamp.microsecond);
    if(stamp.has_offset)
        fields += ", tzinfo=" + stamp_zone(stamp.offset_minutes);
    return "datetime.datetime(" + fields + ')';
}

}

#endif
