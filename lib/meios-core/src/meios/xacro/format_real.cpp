#include "eval_format.h"
#include "eval_parser.h"
#include "format_spec.h"
#include "eval_session.h"
#include "numeric_detail.h"
#include "eval_numeric_ops.h"

#include "meios/xacro/value.h"
#include "meios/xacro/value_render.h"

#include "meios/detail/article.h"

#include <cmath>
#include <limits>
#include <string>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <algorithm>

namespace meios::detail
{

namespace
{

// Past 1074 digits after the point, or 767 significant digits, a double's exact decimal value has only zeros.
constexpr std::int32_t exact_digits = 1100;

char lowered(char conversion)
{
    return conversion >= 'A' && conversion <= 'Z' ? static_cast<char>(conversion - 'A' + 'a') : conversion;
}

bool is_number(const value &v)
{
    const value_kind kind = v.kind();
    return kind == value_kind::boolean || kind == value_kind::integer || kind == value_kind::real || kind == value_kind::wide_integer;
}

// A field is never shorter than this, so a width or precision whose field crosses the ceiling refuses before a digit
// is printed, and a field that fits is never refused on an estimate.
std::size_t least_length(const format_spec &spec, std::int32_t precision, bool finite)
{
    const auto digits = static_cast<std::size_t>(precision);
    const std::size_t point = precision > 0 || spec.flags.alternate ? 1 : 0;
    std::size_t body = 3;
    if(finite && lowered(spec.conversion) == 'f')
        body = 1 + point + digits;
    else if(finite && lowered(spec.conversion) == 'e')
        body = 1 + point + digits + 4;
    else if(finite)
        body = spec.flags.alternate ? std::max<std::size_t>(digits, 1) : 1;
    return std::max(static_cast<std::size_t>(spec.width), body);
}

std::string with_point(std::string text)
{
    if(text.find('.') == std::string::npos)
        text.insert(std::min(text.find('e'), text.size()), 1, '.');
    return text;
}

std::string without_trailing_zeros(std::string text)
{
    const std::size_t exponent = std::min(text.find('e'), text.size());
    if(text.find('.') == std::string::npos)
        return text;
    std::size_t last = text.find_last_not_of('0', exponent - 1);
    if(text[last] == '.')
        --last;
    return text.erase(last + 1, exponent - last - 1);
}

// The exponent is the one the value takes once rounded to the significant digits, so 999999.5 at six digits reads 6.
std::string general_body(double magnitude, std::int32_t precision, bool alternate)
{
    const std::int32_t significant = precision == 0 ? 1 : precision;
    const std::int32_t working = alternate ? significant : std::min(significant, exact_digits);
    const std::string scientific = print_scientific(magnitude, working - 1);
    const std::size_t e_pos = scientific.find('e');
    if(e_pos == std::string::npos)
        return std::string();
    const std::int32_t exponent = std::atoi(scientific.c_str() + e_pos + 1);
    const std::int64_t fraction = std::int64_t{ significant } - 1 - exponent;
    if(exponent < -4 || exponent >= significant)
        return alternate ? with_point(scientific) : without_trailing_zeros(scientific);
    if(alternate && fraction > std::numeric_limits<std::int32_t>::max())
        return std::string();
    std::string body = print_fixed(magnitude, static_cast<std::int32_t>(alternate ? fraction : std::min<std::int64_t>(fraction, exact_digits)));
    if(body.empty())
        return body;
    return alternate ? with_point(body) : without_trailing_zeros(body);
}

std::string finite_body(const format_spec &spec, double magnitude, std::int32_t precision)
{
    std::string body;
    if(lowered(spec.conversion) == 'f')
        body = print_fixed(magnitude, precision);
    else if(lowered(spec.conversion) == 'e')
        body = print_scientific(magnitude, precision);
    else
        return general_body(magnitude, precision, spec.flags.alternate);
    return spec.flags.alternate && !body.empty() ? with_point(body) : body;
}

std::string spelled(const format_spec &spec, double number, std::int32_t precision)
{
    std::string body = !std::isfinite(number) ? std::string(std::isnan(number) ? "nan" : "inf") : finite_body(spec, std::fabs(number), precision);
    if(spec.conversion >= 'A' && spec.conversion <= 'Z')
        std::transform(body.begin(), body.end(), body.begin(), [](char c) { return c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c; });
    return body;
}

// Python drops a NaN's sign, and its zero flag pads an infinity or a NaN with zeros as it pads digits.
std::string padded(const format_spec &spec, double number, const std::string &body)
{
    std::string sign = spec.flags.plus ? "+" : spec.flags.space ? " " : "";
    if(std::signbit(number) && !std::isnan(number))
        sign = "-";
    const std::size_t length = sign.size() + body.size();
    const std::size_t fill = static_cast<std::size_t>(spec.width) > length ? static_cast<std::size_t>(spec.width) - length : 0;
    if(spec.flags.left)
        return sign + body + std::string(fill, ' ');
    if(spec.flags.zero)
        return sign + std::string(fill, '0') + body;
    return std::string(fill, ' ') + sign + body;
}

}

std::optional<std::string> format_real(parser &p, const format_spec &spec, const value &operand)
{
    if(!is_number(operand))
    {
        p.fail("the '" + std::string(1, spec.conversion) + "' conversion formats a number, not " + with_article(kind_name(operand.kind())));
        return std::nullopt;
    }
    const double number = need_double(p, operand);
    const std::int32_t precision = spec.precision.value_or(6);
    if(!p.ok)
        return std::nullopt;
    if(!p.session.admits_string_length(least_length(spec, precision, std::isfinite(number)), p.log, p.anchor))
    {
        p.refuse_exhausted();
        return std::nullopt;
    }
    const std::string body = spelled(spec, number, precision);
    if(body.empty())
    {
        p.fail("the formatted real did not fit the buffer sized for it");
        return std::nullopt;
    }
    return padded(spec, number, body);
}

}
