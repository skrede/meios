#include "eval_parser.h"
#include "eval_session.h"
#include "eval_string_ops.h"
#include "eval_numeric_ops.h"

#include "meios/xacro/value.h"
#include "meios/xacro/value_render.h"

#include "meios/detail/article.h"

#include <limits>
#include <string>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <optional>

namespace meios::detail
{
namespace
{

// A count of another kind is a type mismatch, left in the category a lenient policy may soften as
// concatenation leaves its own; a count past 64 bits is a fault even beside the empty string.
std::optional<std::int64_t> repetition_count(parser &p, const value &count)
{
    if(const std::optional<bool> flag = count.boolean())
        return *flag ? 1 : 0;
    if(const std::optional<std::int64_t> number = count.integer())
        return number;
    if(count.kind() == value_kind::wide_integer)
        p.fail("a repetition count past 64 bits does not size a string");
    else
        p.fail_unsupported("a string repeats only by an integer count, not by " + with_article(kind_name(count.kind())) + " — use eval-python");
    return std::nullopt;
}

// Admitted before anything is built, so a count sizing a string past the ceiling costs no allocation;
// a product the size type cannot hold crosses every ceiling.
bool admits_repetition(parser &p, std::size_t length, std::uint64_t times)
{
    const bool fits = times <= std::numeric_limits<std::size_t>::max() / length;
    if(!fits)
        latch_exhausted(p.session, "string length", p.log, p.anchor);
    else if(p.session.admits_string_length(static_cast<std::size_t>(length * times), p.log, p.anchor))
        return true;
    return p.refuse_exhausted();
}

value repeated(parser &p, const std::string &text, std::int64_t count)
{
    if(count <= 0 || text.empty())
        return text_result(p, std::string());
    const auto times = static_cast<std::uint64_t>(count);
    if(!admits_repetition(p, text.size(), times))
        return value{};
    std::string out;
    out.reserve(static_cast<std::size_t>(text.size() * times));
    for(std::uint64_t at = 0; at < times; ++at)
        out += text;
    return text_result(p, std::move(out));
}

}

value repeat_text(parser &p, const value &a, const value &b)
{
    const bool text_first = a.kind() == value_kind::string;
    const std::optional<std::int64_t> count = repetition_count(p, text_first ? b : a);
    if(!count)
        return value{};
    return repeated(p, *(text_first ? a : b).text(), *count);
}

std::optional<std::strong_ordering> text_order(const value &a, const value &b)
{
    const std::optional<std::string> left = a.text();
    const std::optional<std::string> right = b.text();
    if(!left || !right)
        return std::nullopt;
    return *left <=> *right;
}

}
