#ifndef HPP_GUARD_MEIOS_XACRO_VALUE_RENDER_H
#define HPP_GUARD_MEIOS_XACRO_VALUE_RENDER_H

#include "meios/xacro/value.h"

#include "meios/xacro/detail/numeric.h"
#include "meios/xacro/detail/value_key.h"
#include "meios/xacro/detail/timestamp_text.h"

#include <string>
#include <optional>
#include <string_view>

namespace meios
{

// A collection yields no text, so one in mixed document text becomes a typed, located failure, not invented XML.
inline std::optional<std::string> render_scalar(const value &subject)
{
    switch(subject.kind())
    {
        case value_kind::null:         return std::string("None");
        case value_kind::boolean:      return *subject.boolean() ? "True" : "False";
        case value_kind::integer:      return std::to_string(*subject.integer());
        case value_kind::real:         return detail::print_double(*subject.real());
        case value_kind::string:       return *subject.text();
        case value_kind::wide_integer: return subject.wide()->spelling();
        case value_kind::timestamp:    return detail::str_text(*subject.timestamp_value());
        default:                       return std::nullopt;
    }
}

inline std::string render_scalar(const detail::scalar_key &key)
{
    switch(key.kind())
    {
        case value_kind::null:    return std::string("None");
        case value_kind::boolean: return *key.boolean() ? "True" : "False";
        case value_kind::integer: return std::to_string(*key.integer());
        case value_kind::real:    return detail::print_double(*key.real());
        default:                  return *key.text();
    }
}

inline std::string_view kind_name(value_kind kind)
{
    switch(kind)
    {
        case value_kind::null:         return "null";
        case value_kind::boolean:      return "boolean";
        case value_kind::integer:      return "integer";
        case value_kind::real:         return "real";
        case value_kind::string:       return "string";
        case value_kind::sequence:     return "sequence";
        case value_kind::wide_integer: return "integer";
        case value_kind::timestamp:    return "timestamp";
        default:                       return "mapping";
    }
}

}

#endif
