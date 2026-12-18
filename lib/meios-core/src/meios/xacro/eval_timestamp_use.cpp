#include "lexer.h"
#include "eval_parser.h"
#include "eval_equality.h"
#include "eval_keys_view.h"
#include "eval_timestamp_use.h"

#include "meios/xacro/value.h"

#include "meios/xacro/detail/timestamp.h"

#include <string>
#include <vector>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <algorithm>
#include <string_view>

namespace meios::detail
{
namespace
{

enum class stamp_class
{
    date,
    naive,
    aware,
};

stamp_class class_of(const timestamp &t)
{
    if(!t.has_time)
        return stamp_class::date;
    return t.has_offset ? stamp_class::aware : stamp_class::naive;
}

// Days from 1970-01-01 in the proleptic Gregorian calendar, by H. Hinnant's days_from_civil algorithm
// ("chrono-Compatible Low-Level Date Algorithms", https://howardhinnant.github.io/date_algorithms.html).
std::int64_t days_from_civil(std::int64_t year, std::int64_t month, std::int64_t day)
{
    const std::int64_t y       = month <= 2 ? year - 1 : year;
    const std::int64_t era     = (y >= 0 ? y : y - 399) / 400;
    const std::int64_t of_era  = y - era * 400;
    const std::int64_t of_year = (153 * (month > 2 ? month - 3 : month + 9) + 2) / 5 + day - 1;
    return era * 146'097 + of_era * 365 + of_era / 4 - of_era / 100 + of_year - 719'468;
}

// Years 1 to 9999 bound this to about 3.2e17 microseconds, well inside 64 bits.
std::int64_t microseconds_of(const timestamp &t)
{
    const std::int64_t clock = ((std::int64_t{t.hour} * 60 + t.minute) * 60 + t.second) * 1'000'000 + t.microsecond;
    const std::int64_t local = days_from_civil(t.year, t.month, t.day) * 86'400'000'000 + (t.has_time ? clock : 0);
    return t.has_offset ? local - std::int64_t{t.offset_minutes} * 60'000'000 : local;
}

std::string named_stamp(const value &one)
{
    const std::optional<timestamp> stamp = one.timestamp_value();
    if(!stamp)
        return named_kind(one);
    switch(class_of(*stamp))
    {
        case stamp_class::date:
            return "a date";
        case stamp_class::naive:
            return "a datetime without an offset";
        default:
            return "a datetime with an offset";
    }
}

bool is_stamp(const value &one)
{
    return one.kind() == value_kind::timestamp;
}

}

bool same_timestamp(const timestamp &a, const timestamp &b)
{
    return class_of(a) == class_of(b) && microseconds_of(a) == microseconds_of(b);
}

bool compare_timestamps(parser &p, token_kind op, const value &a, const value &b)
{
    if(op == token_kind::equal_equal || op == token_kind::not_equal)
    {
        const bool same = python_equal(p, a, b);
        return p.ok && same == (op == token_kind::equal_equal);
    }
    const std::optional<timestamp> left  = a.timestamp_value();
    const std::optional<timestamp> right = b.timestamp_value();
    if(!left || !right || class_of(*left) != class_of(*right))
    {
        p.fail(named_stamp(a) + " is not ordered against " + named_stamp(b));
        return false;
    }
    return comparison_holds(op, microseconds_of(*left) <=> microseconds_of(*right));
}

bool same_timestamp_sort(const value &a, const value &b)
{
    const std::optional<timestamp> left  = a.timestamp_value();
    const std::optional<timestamp> right = b.timestamp_value();
    return left && right && class_of(*left) == class_of(*right);
}

bool holds_timestamp(const std::vector<value> &args)
{
    return std::ranges::any_of(args, is_stamp);
}

// The first of equal arguments is the answer, as Python keeps it.
value timestamp_extreme(parser &p, std::string_view name, const std::vector<value> &args)
{
    if(args.size() == 1)
        return refuse_timestamp_misuse(p, std::string(name) + "() over");
    const token_kind wanted = name == "max" ? token_kind::greater : token_kind::less;
    value best              = args[0];
    for(std::size_t i = 1; p.ok && i < args.size(); ++i)
        if(compare_link(p, wanted, false, args[i], best))
            best = args[i];
    return p.ok ? best : value{};
}

value refuse_timestamp_use(parser &p, std::string_view what)
{
    return p.fail_unsupported(std::string(what) + " a date or time is not computed by the built-in evaluator — use eval-python");
}

value refuse_timestamp_misuse(parser &p, std::string_view what)
{
    return p.fail(std::string(what) + " a date or time is a type error, as Python defines no such operation on one");
}

}
