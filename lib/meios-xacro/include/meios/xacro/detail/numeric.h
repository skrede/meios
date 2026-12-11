#ifndef HPP_GUARD_MEIOS_XACRO_DETAIL_NUMERIC_H
#define HPP_GUARD_MEIOS_XACRO_DETAIL_NUMERIC_H

#include <string>
#include <cstdint>
#include <string_view>

namespace meios::detail
{

enum class notation
{
    fixed,
    scientific
};

double parse_double(std::string_view text, bool &ok);

std::int64_t parse_int(std::string_view text, bool &ok);

double out_of_range_real(std::string_view spelled);

notation choose_notation(std::int32_t exponent);

std::string print_double(double number);

}

#endif
