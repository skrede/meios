#include "eval_parser.h"
#include "eval_session.h"
#include "eval_list_ops.h"
#include "eval_keys_view.h"
#include "eval_string_ops.h"
#include "eval_numeric_ops.h"

#include "meios/xacro/value.h"

#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/source_location.h"

#include <limits>
#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <optional>
#include <string_view>

namespace meios::detail
{
namespace
{

using session_charge = bool (eval_session::*)(std::size_t, log_sink &, const source_location &);

// A product the size type cannot hold crosses every ceiling.
bool admits_copies(parser &p, std::size_t amount, std::uint64_t times, session_charge charge, std::string_view axis)
{
    const bool fits = amount == 0 || times <= std::numeric_limits<std::size_t>::max() / amount;
    if(!fits)
        latch_exhausted(p.session, axis, p.log, p.anchor);
    else if((p.session.*charge)(static_cast<std::size_t>(amount * times), p.log, p.anchor))
        return true;
    return p.refuse_exhausted();
}

std::size_t element_bytes(const value &list)
{
    std::size_t bytes = 0;
    for(std::size_t at = 0; at < list.size(); ++at)
        bytes += stored_bytes(*list.at(at));
    return bytes;
}

// At least one copy is asked for, so what counting the bytes reads is paid for by the charge that follows.
bool admits_list(parser &p, const value &list, std::uint64_t times)
{
    return admits_copies(p, list.size(), times, &eval_session::charge_elements, "collection element")
        && admits_copies(p, element_bytes(list), times, &eval_session::charge_bytes, "byte");
}

void append(std::vector<value> &items, const value &list)
{
    for(std::size_t at = 0; at < list.size(); ++at)
        items.push_back(list.from_yaml() ? list.at(at)->without_yaml_origin() : *list.at(at));
}

bool joins(const value &one)
{
    return one.kind() == value_kind::sequence && !one.is_keys_view();
}

}

value join_lists(parser &p, const value &a, const value &b)
{
    if(!joins(a) || !joins(b))
        return p.fail("a list joins only with another list, not with " + named_kind(joins(a) || b.is_keys_view() ? b : a));
    if(!admits_list(p, a, 1) || !admits_list(p, b, 1))
        return value{};
    std::vector<value> items;
    items.reserve(a.size() + b.size());
    append(items, a);
    append(items, b);
    return value::make_sequence(std::move(items));
}

value repeat_list(parser &p, const value &a, const value &b)
{
    const bool list_first                   = a.kind() == value_kind::sequence;
    const value &list                       = list_first ? a : b;
    if(a.is_keys_view() || b.is_keys_view())
        return p.fail("the result of keys() is not a list to repeat");
    const std::optional<std::int64_t> count = repetition_count(p, list_first ? b : a, "a list");
    if(!count)
        return value{};
    if(*count <= 0 || list.size() == 0)
        return value::make_sequence({});
    const auto times = static_cast<std::uint64_t>(*count);
    if(!admits_list(p, list, times))
        return value{};
    std::vector<value> items;
    items.reserve(static_cast<std::size_t>(list.size() * times));
    for(std::uint64_t at = 0; at < times; ++at)
        append(items, list);
    return value::make_sequence(std::move(items));
}

}
