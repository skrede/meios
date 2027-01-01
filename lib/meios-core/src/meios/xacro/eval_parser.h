#ifndef HPP_GUARD_MEIOS_XACRO_EVAL_PARSER_H
#define HPP_GUARD_MEIOS_XACRO_EVAL_PARSER_H

#include "lexer.h"
#include "eval_spans.h"
#include "eval_session.h"

#include "meios/xacro/value.h"
#include "meios/xacro/eval_scope.h"
#include "meios/xacro/core_evaluator.h"
#include "meios/xacro/scope_namespace.h"

#include "meios/xacro/detail/numeric.h"
#include "meios/xacro/detail/wide_integer.h"

#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/diagnostic_code.h"
#include "meios/diagnostic/source_location.h"

#include <span>
#include <string>
#include <vector>
#include <compare>
#include <cstdint>
#include <cstddef>
#include <optional>
#include <string_view>

namespace meios::detail
{

struct loop_binding;

// Shared with the walk ahead of the parser, which refuses the same conditional where its arm is never taken.
inline constexpr std::string_view missing_else = "expected 'else' in conditional";

struct parser
{
    parser(const std::vector<token> &token_stream, const eval_scope &names, log_sink &sink,
           eval_session &load, const source_location &origin = {})
        : tokens(token_stream), spans(build_token_spans(token_stream)), scope(names), log(sink),
          session(load), loops(nullptr), anchor(origin), pos(0), nesting(0), ok(true),
          failure(eval_failure_kind::none)
    {}

    const token &peek() const { return tokens[pos]; }
    bool at(token_kind kind) const { return tokens[pos].kind == kind; }
    bool accept(token_kind kind) { if(at(kind)) { ++pos; return true; } return false; }
    value fail(const std::string &message, diagnostic_code code = diagnostic_code::expression_error);
    value fail_unsupported(const std::string &message);
    // A refusal whose record its source already logged, so only the kind travels on.
    value fail_reported(eval_failure_kind kind);
    // Charges one evaluation step and one nesting level above the spans the parser stands in, so a parser and the levels
    // beneath it share one ceiling. The session reports and latches a crossed ceiling itself; a refusal here only records
    // the category.
    bool enter_level();
    void leave_level() { --nesting; }
    bool refuse_exhausted();
    // Marked where the construct is exercised and nowhere else, so what a load reports is
    // what it did rather than what a reader believed it would do.
    void exercised(evaluator_construct one) { session.counters.constructs.mark(one); }

    const std::vector<token> &tokens;
    token_spans spans;
    const eval_scope &scope;
    log_sink &log;
    eval_session &session;
    // The innermost open loop of a comprehension, null where none is open.
    const loop_binding *loops;
    source_location anchor;
    std::size_t pos;
    std::size_t nesting;
    bool ok;
    eval_failure_kind failure;
};

// The level a refused entry abandons is released by the same unwind that abandons it, rather than by a decrement
// repeated at each of a level's early returns.
struct level_guard
{
    explicit level_guard(parser &owner) : p(owner), entered(owner.enter_level()) {}

    level_guard(const level_guard &) = delete;

    ~level_guard() { if(entered) p.leave_level(); }

    bool admitted() const { return entered; }

private:
    parser &p;
    bool entered;
};

inline bool is_int(const value &v)
{
    return v.kind() == value_kind::boolean || v.kind() == value_kind::integer;
}

// The largest 64-bit integer rounds up to 2^63 as a double, so comparing against it would admit a value one too large.
// The bound is the smallest excluded power of two, compared strictly, which a not-a-number also fails.
inline std::optional<std::int64_t> int_from_double(double number)
{
    constexpr double excluded = 9223372036854775808.0;
    if(!(number >= -excluded && number < excluded))
        return std::nullopt;
    return static_cast<std::int64_t>(number);
}

inline std::optional<std::int64_t> as_int(const value &v)
{
    if(std::optional<bool> flag = v.boolean())
        return *flag ? 1 : 0;
    if(std::optional<std::int64_t> number = v.integer())
        return number;
    if(std::optional<double> number = v.real())
        return int_from_double(*number);
    return std::nullopt;
}

// A wide integer reads as the real nearest it, ties to even, and as nothing past the double range.
inline std::optional<double> as_double(const value &v)
{
    if(std::optional<bool> flag = v.boolean())
        return *flag ? 1.0 : 0.0;
    if(std::optional<std::int64_t> number = v.integer())
        return static_cast<double>(*number);
    if(const std::optional<wide_integer> wide = v.wide())
    {
        bool read = false;
        const double nearest = parse_double(wide->spelling(), read);
        return read ? std::optional<double>(nearest) : std::nullopt;
    }
    return v.real();
}

// Null is false, and a string, a sequence or a mapping is false exactly when it holds nothing.
inline std::optional<bool> truthy(const value &v)
{
    if(v.kind() == value_kind::null)
        return false;
    if(v.kind() == value_kind::string)
        return !v.text()->empty();
    if(v.kind() == value_kind::sequence || v.kind() == value_kind::mapping)
        return v.size() != 0;
    if(v.kind() == value_kind::wide_integer || v.kind() == value_kind::timestamp)
        return true;
    if(std::optional<double> number = as_double(v))
        return *number != 0.0;
    return std::nullopt;
}

bool refuse_malformed_syntax(parser &p, std::string_view source);
value parse_ternary(parser &p);
value parse_or(parser &p);
value parse_and(parser &p);
value parse_not(parser &p);
value parse_membership(parser &p);
value parse_comparison(parser &p);
bool is_comparison(token_kind kind);
bool compare_link(parser &p, token_kind op, bool negated, const value &left, const value &right);
bool comparison_holds(token_kind op, std::partial_ordering order);
// Reads the operators from `|` to the sums, those binding at the weakest level asked for and tighter.
value parse_binary(parser &p, std::uint32_t weakest = 1);
value parse_mul(parser &p);
value parse_unary(parser &p);
value parse_power(parser &p);
value parse_postfix(parser &p);
value parse_atom(parser &p);
value parse_name(parser &p);
value call_name(parser &p, std::string_view name);
std::string not_defined(std::string_view name);
std::string undefined_name(const eval_scope &scope, std::string_view name);
value parse_dict(parser &p);
value parse_dotted(parser &p, std::string_view head);
value namespace_member(parser &p, const scope_namespace &space, std::string_view spelling, std::string_view member);
value refuse_namespace_read(parser &p, std::string_view spelling);
value refuse_call_target(parser &p, std::string_view head, std::string_view member);
value parse_member(parser &p, const value &base);
value member_of(parser &p, const value &base, std::string_view member);
value index_into(parser &p, const value &container, const value &key);
std::span<const std::string_view> colliding_members();
value call_math(parser &p, std::string_view name, const std::vector<value> &args);

}

#endif
