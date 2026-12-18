#ifndef HPP_GUARD_MEIOS_XACRO_VALUE_KIND_H
#define HPP_GUARD_MEIOS_XACRO_VALUE_KIND_H

namespace meios
{

enum class value_kind
{
    null,
    boolean,
    integer,
    real,
    string,
    sequence,
    mapping,
    wide_integer,
    timestamp,
};

}

#endif
