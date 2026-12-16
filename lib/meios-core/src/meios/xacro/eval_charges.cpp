#include "eval_parser.h"
#include "eval_session.h"
#include "eval_numeric_ops.h"

#include "meios/xacro/value.h"

#include "meios/xacro/detail/wide_integer.h"

#include <cmath>
#include <limits>
#include <string>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <optional>
#include <algorithm>
#include <string_view>

namespace meios::detail
{

namespace
{

bool bounded_operand(parser &p, const std::optional<double> &operand)
{
    return !operand || !std::isfinite(*operand) || p.session.admits_numeric_magnitude(std::fabs(*operand), p.log, p.anchor);
}

}

// Length is the byte count of the produced text, not its code points: what the ceiling bounds is
// the memory the string occupies. The cumulative byte axis is charged the same production, so a
// load that never builds one oversized string is still bounded in what it builds altogether.
value text_result(parser &p, std::string text)
{
    const std::size_t length = text.size();
    if(!p.session.admits_string_length(length, p.log, p.anchor)
       || !p.session.charge_bytes(length, p.log, p.anchor))
    {
        p.refuse_exhausted();
        return value{};
    }
    return value{ std::move(text) };
}

bool admits_element(parser &p)
{
    if(p.session.charge_elements(1, p.log, p.anchor))
        return true;
    return p.refuse_exhausted();
}

std::size_t stored_bytes(const value &item)
{
    if(const std::optional<std::string> text = item.text())
        return text->size();
    const std::optional<wide_integer> wide = item.wide();
    return wide ? wide->spelling().size() : 0;
}

bool admits_stored_bytes(parser &p, const value &item)
{
    const std::size_t bytes = stored_bytes(item);
    if(bytes == 0 || p.session.charge_bytes(bytes, p.log, p.anchor))
        return true;
    return p.refuse_exhausted();
}

bool admits_container_of(parser &p, const value &item)
{
    if(p.session.admits_container_depth(item.depth() + 1, p.log, p.anchor))
        return true;
    return p.refuse_exhausted();
}

bool admits_reading_of(parser &p, std::uint64_t bytes)
{
    constexpr std::uint64_t bytes_per_step = 1'000;
    const std::uint64_t most               = std::numeric_limits<std::size_t>::max();
    if(p.session.charge_steps(static_cast<std::size_t>(std::min(bytes / bytes_per_step, most)), p.log, p.anchor))
        return true;
    return p.refuse_exhausted();
}

bool admits_search_of(parser &p, std::size_t text, std::size_t pattern)
{
    const std::uint64_t starts = text < pattern ? 0 : std::uint64_t{text} - pattern + 1;
    return admits_reading_of(p, text + starts * pattern);
}

bool refuses_kept_source(parser &p, std::string_view name, const value &one)
{
    if(one.is_kept_source())
        p.fail_unsupported("'" + std::string(name) + "' holds the source text of an unsupported expression, which no expression computes on — use eval-python");
    return one.is_kept_source();
}

value read_copy(parser &p, const value &one)
{
    return admits_reading_of(p, stored_bytes(one)) ? one : value{};
}

value read_named(parser &p, std::string_view name, const value &one)
{
    return refuses_kept_source(p, name, one) ? value{} : read_copy(p, one);
}

// Only a finite real operand is bounded: an integer operand of a power computed as a real, like an infinity or a NaN,
// costs no more than the one std::pow call. An operand with no arithmetic meaning is admitted here and refuses below,
// where the diagnostic names its kind rather than a ceiling it never reached.
bool admits_power(parser &p, const value &a, const value &b)
{
    const std::optional<double> base = a.real();
    const std::optional<double> exponent = b.real();
    if(bounded_operand(p, base) && bounded_operand(p, exponent))
        return true;
    return p.refuse_exhausted();
}

bool admits_digits(parser &p, const value &v)
{
    const std::optional<wide_integer> wide = v.wide();
    if(!wide)
        return true;
    const std::size_t digits = wide->spelling().size() - (wide->negative() ? 1 : 0);
    if(p.session.charge_steps(digits / 9 + 1, p.log, p.anchor))
        return true;
    return p.refuse_exhausted();
}

}
