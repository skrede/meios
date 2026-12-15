#include "lexer.h"
#include "eval_slice.h"
#include "eval_parser.h"
#include "weighted_level.h"
#include "eval_numeric_ops.h"

#include "meios/xacro/value.h"
#include "meios/xacro/value_render.h"

#include "meios/xacro/detail/wide_integer.h"

#include "meios/detail/article.h"

#include <array>
#include <limits>
#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <optional>
#include <algorithm>

namespace meios::detail
{
namespace
{

// Start, stop and step, each absent where nothing or None is written.
using slice_bounds = std::array<std::optional<std::int64_t>, 3>;

struct index_run
{
    std::int64_t first;
    std::int64_t step;
    std::size_t count;
};

constexpr std::int64_t furthest = std::numeric_limits<std::int64_t>::max();

// So charged, slice bounds nested to the depth ceiling keep the ninefold stack headroom on a 512 KiB thread that the
// grammar's own nesting keeps.
constexpr std::size_t slice_level_cost = 3;

// Nothing past 64 bits lies within a list, and a bound no lower than -furthest can be negated.
std::optional<std::int64_t> bound_of(parser &p, const value &read)
{
    if(!p.ok || read.kind() == value_kind::null)
        return std::nullopt;
    if(const std::optional<wide_integer> wide = read.wide())
        return wide->negative() ? -furthest : furthest;
    if(is_int(read))
        return std::max(*as_int(read), -furthest);
    p.fail("a slice bound must be an integer or None, not " + with_article(kind_name(read.kind())));
    return std::nullopt;
}

bool bound_written(const parser &p)
{
    return !p.at(token_kind::colon) && !p.at(token_kind::rbracket) && !p.at(token_kind::comma);
}

void read_bounds(parser &p, slice_bounds &bounds)
{
    for(std::size_t at = 0; p.ok && at < bounds.size() && (at == 0 || p.accept(token_kind::colon)); ++at)
        if(bound_written(p))
            bounds[at] = bound_of(p, parse_ternary(p));
}

bool closed(parser &p)
{
    if(!p.ok || p.accept(token_kind::rbracket))
        return p.ok;
    if(p.at(token_kind::unsupported))
        p.fail_unsupported("unsupported subscript form at '" + std::string(p.peek().text) + "' — use eval-python");
    else
        p.fail("expected ']' after a subscript key");
    return false;
}

value indexed(parser &p, const value &base)
{
    const value key = parse_ternary(p);
    return closed(p) ? index_into(p, base, key) : value{};
}

// After CPython's PySlice_AdjustIndices (Objects/sliceobject.c): a bound is moved onto the list before anything is added
// to it, so no index leaves the list and no sum overflows.
index_run run_over(const slice_bounds &bounds, std::int64_t extent)
{
    const std::int64_t step = bounds[2].value_or(1);
    const std::int64_t low  = step < 0 ? -1 : 0;
    const std::int64_t high = step < 0 ? extent - 1 : extent;
    const auto onto         = [=](std::int64_t bound) { return std::clamp(bound < 0 ? bound + extent : bound, low, high); };
    const std::int64_t from = bounds[0] ? onto(*bounds[0]) : (step < 0 ? high : low);
    const std::int64_t to   = bounds[1] ? onto(*bounds[1]) : (step < 0 ? low : high);
    const std::int64_t span = step < 0 ? from - to : to - from;
    return index_run{ from, step, span <= 0 ? 0 : static_cast<std::size_t>((span - 1) / (step < 0 ? -step : step) + 1) };
}

value element(const value &list, const index_run &run, std::size_t nth)
{
    return *list.at(static_cast<std::size_t>(run.first + static_cast<std::int64_t>(nth) * run.step));
}

bool admits_run(parser &p, const value &list, const index_run &run)
{
    if(!p.session.charge_elements(run.count, p.log, p.anchor))
        return p.refuse_exhausted();
    for(std::size_t nth = 0; p.ok && nth < run.count; ++nth)
        admits_stored_bytes(p, element(list, run, nth));
    return p.ok;
}

value taken(parser &p, const value &list, const index_run &run)
{
    if(!admits_run(p, list, run))
        return value{};
    p.exercised(evaluator_construct::sequence_slice);
    std::vector<value> items;
    items.reserve(run.count);
    for(std::size_t nth = 0; nth < run.count; ++nth)
        items.push_back(element(list, run, nth));
    const value cut = value::make_sequence(std::move(items));
    return list.from_yaml() ? cut.with_yaml_origin() : cut;
}

value cut_from(parser &p, const value &base, const slice_bounds &bounds)
{
    if(!closed(p))
        return value{};
    if(bounds[2] == 0)
        return p.fail("the step of a slice is zero");
    if(base.kind() == value_kind::string)
        return p.fail_unsupported("a slice of a string is not read by the built-in evaluator — use eval-python");
    if(base.kind() != value_kind::sequence)
        return p.fail(with_article(kind_name(base.kind())) + " cannot be sliced");
    return taken(p, base, run_over(bounds, static_cast<std::int64_t>(base.size())));
}

value sliced(parser &p, const value &base)
{
    const weighted_level_guard levels(p, slice_level_cost);
    if(!levels.admitted())
        return value{};
    slice_bounds bounds;
    read_bounds(p, bounds);
    return cut_from(p, base, bounds);
}

}

value subscripted(parser &p, const value &base)
{
    return p.tokens[p.spans.group_end(p.pos)].kind == token_kind::colon ? sliced(p, base) : indexed(p, base);
}

}
