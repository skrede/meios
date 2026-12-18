#include "timestamp_shape.h"

#include "meios/xacro/detail/timestamp.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <algorithm>
#include <string_view>

namespace meios::detail
{
namespace
{

constexpr std::int32_t minutes_per_day = 24 * 60;

bool is_digit(char one)
{
    return one >= '0' && one <= '9';
}

std::int32_t days_in(std::int32_t year, std::int32_t month)
{
    constexpr std::int32_t lengths[] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    const bool leap = year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
    return month == 2 && leap ? 29 : lengths[month - 1];
}

// The range Python's datetime admits: the proleptic Gregorian calendar from year 1 to 9999, and an offset strictly
// inside a day.
bool exists(const timestamp &stamp)
{
    if(stamp.year < 1 || stamp.month < 1 || stamp.month > 12 || stamp.day < 1 || stamp.day > days_in(stamp.year, stamp.month))
        return false;
    if(stamp.has_time && (stamp.hour > 23 || stamp.minute > 59 || stamp.second > 59))
        return false;
    return !stamp.has_offset || (stamp.offset_minutes > -minutes_per_day && stamp.offset_minutes < minutes_per_day);
}

// PyYAML's timestamp resolver (yaml/resolver.py) and construct_yaml_timestamp (yaml/constructor.py): a date alone
// needs a two-digit month and day, while a datetime admits one digit for the month, the day and the hour. Every field
// but the fraction is a bounded run of digits, and of the fraction only the first six digits are converted.
class scanner
{
public:
    explicit scanner(std::string_view text) : m_stamp(), m_rest(text) {}

    bool matched()
    {
        const std::string_view whole = m_rest;
        if(date(2) && m_rest.empty())
            return true;
        m_rest  = whole;
        m_stamp = timestamp{};
        return date(1) && separator() && clock() && fraction() && zone() && m_rest.empty();
    }

    const timestamp &stamp() const { return m_stamp; }

private:
    timestamp m_stamp;
    std::string_view m_rest;

    std::optional<std::int32_t> digits(std::size_t fewest, std::size_t most)
    {
        std::size_t count   = 0;
        std::int32_t number = 0;
        for(; count < most && count < m_rest.size() && is_digit(m_rest[count]); ++count)
            number = number * 10 + (m_rest[count] - '0');
        if(count < fewest)
            return std::nullopt;
        m_rest.remove_prefix(count);
        return number;
    }

    bool take(char one)
    {
        if(m_rest.empty() || m_rest.front() != one)
            return false;
        m_rest.remove_prefix(1);
        return true;
    }

    std::size_t blanks()
    {
        const std::size_t count = std::min(m_rest.find_first_not_of(" \t"), m_rest.size());
        m_rest.remove_prefix(count);
        return count;
    }

    bool date(std::size_t fewest)
    {
        const std::optional<std::int32_t> year  = digits(4, 4);
        const std::optional<std::int32_t> month = year && take('-') ? digits(fewest, 2) : std::nullopt;
        const std::optional<std::int32_t> day   = month && take('-') ? digits(fewest, 2) : std::nullopt;
        if(!day)
            return false;
        m_stamp.year  = *year;
        m_stamp.month = static_cast<std::uint8_t>(*month);
        m_stamp.day   = static_cast<std::uint8_t>(*day);
        return true;
    }

    bool separator() { return take('T') || take('t') || blanks() > 0; }

    bool clock()
    {
        const std::optional<std::int32_t> hour   = digits(1, 2);
        const std::optional<std::int32_t> minute = hour && take(':') ? digits(2, 2) : std::nullopt;
        const std::optional<std::int32_t> second = minute && take(':') ? digits(2, 2) : std::nullopt;
        if(!second)
            return false;
        m_stamp.has_time = true;
        m_stamp.hour     = static_cast<std::uint8_t>(*hour);
        m_stamp.minute   = static_cast<std::uint8_t>(*minute);
        m_stamp.second   = static_cast<std::uint8_t>(*second);
        return true;
    }

    bool fraction()
    {
        if(!take('.'))
            return true;
        const std::size_t count = std::min(m_rest.find_first_not_of("0123456789"), m_rest.size());
        for(std::size_t at = 0; at < 6; ++at)
            m_stamp.microsecond = m_stamp.microsecond * 10 + (at < count ? m_rest[at] - '0' : 0);
        m_rest.remove_prefix(count);
        return true;
    }

    // Blanks may stand before the offset but not alone at the end, so once anything follows the clock it must be one.
    bool zone()
    {
        if(m_rest.empty())
            return true;
        blanks();
        m_stamp.has_offset = true;
        return take('Z') || offset();
    }

    bool offset()
    {
        const bool west                         = take('-');
        const std::optional<std::int32_t> hours = west || take('+') ? digits(1, 2) : std::nullopt;
        if(!hours)
            return false;
        const std::optional<std::int32_t> minutes = take(':') ? digits(2, 2) : std::optional<std::int32_t>(0);
        if(!minutes)
            return false;
        m_stamp.offset_minutes = static_cast<std::int16_t>((west ? -1 : 1) * (*hours * 60 + *minutes));
        return true;
    }
};

}

std::optional<timestamp_parse> timestamp_shape(std::string_view text)
{
    scanner read(text);
    if(!read.matched())
        return std::nullopt;
    return timestamp_parse{ exists(read.stamp()) ? std::optional<timestamp>(read.stamp()) : std::nullopt };
}

}
