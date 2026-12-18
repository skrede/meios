#include "eval_parser.h"
#include "eval_session.h"
#include "eval_equality.h"
#include "numeric_order.h"
#include "eval_timestamp_use.h"

#include "meios/xacro/value.h"

#include "meios/xacro/detail/value_key.h"

#include <string>
#include <compare>
#include <cstddef>
#include <optional>

namespace meios::detail
{
namespace
{

// Shared containers let a short expression visit one long text, or search one wide mapping, millions of times, so what a
// visit reads is charged and not the visit alone.
constexpr std::size_t bytes_per_step = 1'000;

bool admits_reading(parser &p, std::size_t steps)
{
    if(!p.ok || p.session.charge_steps(steps, p.log, p.anchor))
        return p.ok;
    return p.refuse_exhausted();
}

std::size_t text_bytes(const value &one)
{
    const std::optional<std::string> text = one.text();
    return text ? text->size() : 0;
}

bool admits_pair(parser &p, const value &a, const value &b)
{
    return admits_reading(p, 1 + (text_bytes(a) + text_bytes(b)) / bytes_per_step);
}

bool admits_lookup(parser &p, const scalar_key &key, std::size_t keys)
{
    const std::optional<std::string> text = key.text();
    return admits_reading(p, keys * (sizeof(scalar_key) + (text ? text->size() : 0)) / bytes_per_step);
}

bool refuse_view_equality(parser &p)
{
    p.fail_unsupported("comparing the result of keys() for equality is not read by the built-in evaluator — use eval-python");
    return false;
}

bool same_text(const value &a, const value &b)
{
    return a.text() == b.text();
}

bool same_elements(parser &p, const value &a, const value &b)
{
    bool same = a.size() == b.size();
    for(std::size_t i = 0; same && i < a.size(); ++i)
        same = python_equal(p, *a.at(i), *b.at(i));
    return same;
}

bool same_entry(parser &p, const value &a, const value &b, std::size_t index)
{
    const scalar_key key = *a.key_at(index);
    if(!admits_lookup(p, key, b.size()))
        return false;
    const std::optional<value> other = b.at(key);
    return other && python_equal(p, *a.at(index), *other);
}

bool same_entries(parser &p, const value &a, const value &b)
{
    bool same = a.size() == b.size();
    for(std::size_t i = 0; same && i < a.size(); ++i)
        same = same_entry(p, a, b, i);
    return same;
}

}

bool python_equal(parser &p, const value &a, const value &b)
{
    if(a.is_keys_view() || b.is_keys_view())
        return refuse_view_equality(p);
    if(!admits_pair(p, a, b))
        return false;
    if(const std::optional<std::partial_ordering> order = numeric_order(a, b))
        return *order == std::partial_ordering::equivalent;
    if(a.kind() != b.kind())
        return false;
    if(a.kind() == value_kind::string)
        return same_text(a, b);
    if(a.kind() == value_kind::timestamp)
        return same_timestamp(*a.timestamp_value(), *b.timestamp_value());
    if(a.kind() == value_kind::sequence)
        return same_elements(p, a, b);
    return a.kind() == value_kind::null || (a.kind() == value_kind::mapping && same_entries(p, a, b));
}

bool holds_container(const value &one)
{
    return one.kind() == value_kind::sequence || one.kind() == value_kind::mapping;
}

}
