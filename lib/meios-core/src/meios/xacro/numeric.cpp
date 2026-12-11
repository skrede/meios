#include "numeric_detail.h"

#include "meios/xacro/detail/numeric.h"

#include <cmath>
#include <limits>
#include <string>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <charconv>
#include <algorithm>
#include <string_view>
#include <system_error>

namespace meios::detail
{

#if !MEIOS_HAS_FLOAT_CHARCONV

// For toolchains (historically libc++) lacking float from_chars: strtod runs under an explicit "C" locale so a
// comma-decimal global locale cannot corrupt "." decimals.
double strtod_c_locale(const char *first, char **last)
{
    #if defined(_WIN32)
    static _locale_t c_locale = _create_locale(LC_ALL, "C");
    return _strtod_l(first, last, c_locale);
    #else
    static locale_t c_locale = newlocale(LC_ALL_MASK, "C", static_cast<locale_t>(0));
    locale_t previous = uselocale(c_locale);
    double number = std::strtod(first, last);
    uselocale(previous);
    return number;
    #endif
}

namespace
{

// from_chars reads strtod's "C"-locale subject sequence less the leading white space, the plus
// sign and the hexadecimal form ([charconv.from.chars]).
bool strtod_only_spelling(std::string_view text)
{
    const std::string_view body = text.substr(text.starts_with('-') ? 1 : 0);
    if(body.empty() || std::string_view("0123456789.iInN").find(body.front()) == std::string_view::npos)
        return true;
    return body.starts_with("0x") || body.starts_with("0X");
}

// from_chars refuses a decimal that rounds to an infinity, or a nonzero one that rounds to zero, and
// reads a subnormal; strtod's ERANGE flags the subnormal too, so the range is judged by the value.
bool outside_double_range(std::string_view text, double number)
{
    if(std::isinf(number))
        return text.find_first_of("iI") == std::string_view::npos;
    const std::string_view mantissa = text.substr(0, text.find_first_of("eE"));
    return number == 0.0 && mantissa.find_first_of("123456789") != std::string_view::npos;
}

}

#endif

double parse_double(std::string_view text, bool &ok)
{
#if MEIOS_HAS_FLOAT_CHARCONV
    const char *first = text.data();
    const char *last = text.data() + text.size();
    double number = 0.0;
    std::from_chars_result result = std::from_chars(first, last, number);
    ok = result.ec == std::errc{} && result.ptr == last;
    return ok ? number : 0.0;
#else
    const std::string buffer(text);
    char *stop = nullptr;
    const double number = strtod_c_locale(buffer.c_str(), &stop);
    ok = stop == buffer.c_str() + buffer.size() && !strtod_only_spelling(text) && !outside_double_range(text, number);
    return ok ? number : 0.0;
#endif
}

std::int64_t parse_int(std::string_view text, bool &ok)
{
    const char *first = text.data();
    const char *last = text.data() + text.size();
    std::int64_t number = 0;
    std::from_chars_result result = std::from_chars(first, last, number);
    ok = result.ec == std::errc{} && result.ptr == last;
    return ok ? number : 0;
}

// A well-formed decimal spelling parse_double refuses rounds to an infinity or to zero; the decimal
// exponent of its leading significant digit decides which.
double out_of_range_real(std::string_view spelled)
{
    const bool negative             = spelled.starts_with('-');
    const std::string_view body     = spelled.substr(negative || spelled.starts_with('+') ? 1 : 0);
    const std::size_t mark          = std::min(body.find_first_of("eE"), body.size());
    const std::string_view mantissa = body.substr(0, mark);
    std::string_view exponent       = mark < body.size() ? body.substr(mark + 1) : "0";
    exponent.remove_prefix(exponent.starts_with('+') ? 1 : 0);
    const std::size_t point    = std::min(mantissa.find('.'), mantissa.size());
    const std::size_t lead     = mantissa.find_first_not_of("0.");
    const std::int64_t leading = static_cast<std::int64_t>(point) - static_cast<std::int64_t>(lead) - (lead < point ? 1 : 0);
    bool ok                    = false;
    const std::int64_t power   = parse_int(exponent, ok);
    const bool large           = lead != std::string_view::npos && (ok ? power > -leading : !exponent.starts_with('-'));
    const double magnitude     = large ? std::numeric_limits<double>::infinity() : 0.0;
    return negative ? -magnitude : magnitude;
}

std::string print_double(double number)
{
    std::string text = print_double_shortest(number);
    // Python's str(1.0) is "1.0" where to_chars(1.0) is "1".
    if(text.find_first_of(".eEnN") == std::string::npos)
        text += ".0";
    return text;
}

}
