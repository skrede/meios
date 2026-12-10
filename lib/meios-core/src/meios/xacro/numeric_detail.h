#ifndef HPP_GUARD_MEIOS_XACRO_NUMERIC_DETAIL_H
#define HPP_GUARD_MEIOS_XACRO_NUMERIC_DETAIL_H

#include <string>
#include <cstddef>
#include <cstdint>
#include <version>

#if defined(__cpp_lib_to_chars) && __cpp_lib_to_chars >= 201611L
    #define MEIOS_HAS_FLOAT_CHARCONV 1
#else
    #define MEIOS_HAS_FLOAT_CHARCONV 0
    #if defined(_WIN32)
        #include <clocale>
    #else
        #include <locale.h>
        #if defined(__APPLE__)
            // Under a strict -std (__STRICT_ANSI__) some macOS SDKs hide the POSIX xlocale extensions from
            // <locale.h>; <xlocale.h> declares them unconditionally.
            #include <xlocale.h>
        #endif
    #endif
#endif

namespace meios::detail
{

#if !MEIOS_HAS_FLOAT_CHARCONV

double strtod_c_locale(const char *first, char **last);

int snprintf_c_locale(char *buffer, std::size_t size, bool scientific, int precision, double number);

#endif

std::int32_t fixed_fraction(std::int32_t significant, std::int32_t exponent);

std::string print_finite_shortest(double number);

std::string print_double_shortest(double number);

// The exact decimal digits of a finite whole real, sign included, where the shortest spelling
// that reads back is not exact: past 2^53 it drops digits that rounding restores.
std::string integral_digits(double number);

// Correctly rounded at the given count of digits after the point, locale-free on both paths; an empty
// result means the spelling did not fit the buffer its size was computed for.
std::string print_fixed(double number, std::int32_t precision);
std::string print_scientific(double number, std::int32_t precision);

}

#endif
