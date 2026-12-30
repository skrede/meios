#ifndef HPP_GUARD_MEIOS_XACRO_VALUE_KEY_H
#define HPP_GUARD_MEIOS_XACRO_VALUE_KEY_H

#include "meios/xacro/value_kind.h"

#include <cmath>
#include <string>
#include <cstdint>
#include <variant>
#include <optional>
#include <string_view>

namespace meios
{

namespace detail
{

inline std::optional<std::int64_t> exact_integer(double number)
{
    constexpr double span = 9223372036854775808.0;
    if(!(number >= -span) || !(number < span) || number != std::trunc(number))
        return std::nullopt;
    return static_cast<std::int64_t>(number);
}

// Python compares an int and a float exactly, which int64_t == double does not above 2^53; truncating the double back
// is exact over the whole int64 range.
inline bool integer_equals_real(std::int64_t number, double other)
{
    return exact_integer(other) == number;
}

struct nan_identity
{
    bool operator<(const nan_identity &) const { return false; }
};

// Equality is Python's on the key object: boolean, integer and real compare by numeric value, text and null only within
// their own kind, so 1 and true are one key and '1' and 1 are two.
class scalar_key
{
public:
    using identity = std::variant<std::monostate, nan_identity, std::int64_t, double, std::string_view>;

    scalar_key() : m_data() {}
    explicit scalar_key(bool flag) : m_data(flag) {}
    explicit scalar_key(double number) : m_data(number) {}
    explicit scalar_key(std::int64_t number) : m_data(number) {}
    explicit scalar_key(std::string text) : m_data(std::move(text)) {}

    // Kept, unlike value's deleted overload: a literal key is the ordinary case, and without it the pointer would
    // convert to bool ahead of std::string.
    explicit scalar_key(const char *text) : m_data(std::string(text)) {}

    value_kind kind() const { return static_cast<value_kind>(m_data.index()); }

    std::optional<bool> boolean() const { return held<bool>(); }
    std::optional<double> real() const { return held<double>(); }
    std::optional<std::int64_t> integer() const { return held<std::int64_t>(); }
    std::optional<std::string> text() const { return held<std::string>(); }

    bool operator==(const scalar_key &other) const
    {
        if(!in_numeric_tower() || !other.in_numeric_tower())
            return m_data == other.m_data;
        return same_number(other);
    }

    bool operator==(std::string_view other) const
    {
        const std::string *stored = std::get_if<std::string>(&m_data);
        return stored != nullptr && *stored == other;
    }

    // One ordered value for all the keys a Python dict holds as one. Every NaN is one key, unlike in the comparison:
    // PyYAML reads each NaN spelling as one shared object, and a dict matches a key by identity before equality.
    // A text is borrowed from this key.
    identity dict_identity() const
    {
        if(const std::string *text = std::get_if<std::string>(&m_data))
            return std::string_view(*text);
        if(const std::optional<std::int64_t> number = whole())
            return *number;
        const double *number = std::get_if<double>(&m_data);
        if(number == nullptr)
            return std::monostate{};
        if(std::isnan(*number))
            return nan_identity{};
        if(const std::optional<std::int64_t> exact = exact_integer(*number))
            return *exact;
        return *number;
    }

private:
    std::variant<std::monostate, bool, std::int64_t, double, std::string> m_data;

    template <typename T>
    std::optional<T> held() const
    {
        const T *stored = std::get_if<T>(&m_data);
        return stored == nullptr ? std::nullopt : std::optional<T>(*stored);
    }

    bool in_numeric_tower() const
    {
        return kind() == value_kind::boolean || kind() == value_kind::integer
            || kind() == value_kind::real;
    }

    std::optional<std::int64_t> whole() const
    {
        if(const bool *flag = std::get_if<bool>(&m_data))
            return static_cast<std::int64_t>(*flag);
        return integer();
    }

    bool same_number(const scalar_key &other) const
    {
        const std::optional<std::int64_t> mine = whole();
        const std::optional<std::int64_t> theirs = other.whole();
        if(mine && theirs)
            return *mine == *theirs;
        if(mine)
            return integer_equals_real(*mine, *other.real());
        if(theirs)
            return integer_equals_real(*theirs, *real());
        return *real() == *other.real();
    }
};

}

}

#endif
