#include "quote_scan.h"
#include "substitution_lex.h"
#include "substitution_detail.h"

#include "meios/xacro/container_marker.h"

#include "meios/diagnostic/level.h"
#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/diagnostic_code.h"

#include <string>
#include <cstddef>
#include <optional>
#include <string_view>

namespace meios::detail
{

namespace
{

bool refuse_held(subst_ctx &ctx, std::string_view held)
{
    refuse_terminal(ctx, diagnostic_code::unterminated_substitution,
                    "a command's text holds '" + std::string(held) + "', which a command cannot hold: it ends at its first ')'");
    return true;
}

// A '$' or a '(' left in a command's resolved text refuses, so a span nested in a command and a
// parenthesis among its words refuse alike.
bool refuse_command_text(subst_ctx &ctx, std::string_view text, std::string_view refused)
{
    const std::size_t at = text.find_first_of(refused);
    return at != std::string_view::npos && refuse_held(ctx, text.substr(at, 1));
}

// The inner command ends the outer at its own ')', leaving the inner opener unclosed, so this refuses before the inner
// scan would report an unterminated span.
bool refuse_nested_command(subst_ctx &ctx, std::string_view inner, std::size_t span_offset)
{
    if(names_evaluation(inner) || inner.find("$(") == std::string_view::npos)
        return false;
    refine_span_column(ctx, span_offset);
    return refuse_held(ctx, "$(");
}

// Never fabricated or blanked, so the output visibly carries the unevaluated expression. A condition resolves under
// the fail policy elsewhere, so leniency reaches text and attribute spans only.
bool leave_verbatim(subst_ctx &ctx, std::string_view span, std::size_t span_offset, std::string &out)
{
    if(ctx.last_kind != eval_failure_kind::unsupported
       || (ctx.mode != eval_policy::warn && ctx.mode != eval_policy::skip))
        return false;
    if(ctx.mode == eval_policy::warn)
        ctx.log.log(level::warn, diagnostic_code::unsupported_expression, ctx.at,
            "left an unsupported substitution verbatim at offset " + std::to_string(span_offset)
                + " in " + ctx.document.string());
    out.append(span);
    ctx.kept_source = true;
    return true;
}

// The ceiling this level answers to is the one the expression grammar's own descent answers to.
bool scan_nested(subst_ctx &ctx, std::string_view inner, std::string &out, std::size_t base)
{
    const span_level level(ctx, nested_scan_cost);
    return level.admitted() && scan(ctx, inner, out, base);
}

// The inner text is expanded before it is evaluated or dispatched, so a package-locating command inside a quoted
// literal is already a path when the expression runs; only the evaluation command's body may hold a '$' or a '('.
// `span_offset` accumulates over nested scans, and the outer span is re-anchored after a nested scan clobbers ctx.at.
std::optional<std::string> resolve_span(subst_ctx &ctx, char opener, std::string_view inner,
                                        std::size_t span_offset)
{
    if(opener == '(' && refuse_nested_command(ctx, inner, span_offset))
        return std::nullopt;
    std::string resolved;
    if(!scan_nested(ctx, inner, resolved, span_offset + 2))
        return std::nullopt;
    refine_span_column(ctx, span_offset);
    ctx.last_kind = eval_failure_kind::none;
    if(opener == '{')
        return eval_stripped(ctx, resolved);
    if(!names_evaluation(resolved) && refuse_command_text(ctx, resolved, "$("))
        return std::nullopt;
    if(ctx.include)
        ctx.include->span_offset = span_offset;
    return dispatch(ctx, resolved);
}

// Only an injected backend writes marker bytes, so a built-in result holding one is written as is for the output check
// to refuse.
std::string_view written_span(const subst_ctx &ctx, const std::string &result)
{
    if(!ctx.backend)
        return result;
    if(marks_null(result))
        return "None";
    return marks_nonfinite(result) ? std::string_view(result).substr(1) : std::string_view(result);
}

// Kept out of expand_span so the views it writes take no slot in each nested span's frame.
bool write_span(subst_ctx &ctx, const std::optional<std::string> &result, std::string_view span, std::size_t span_offset, std::string &out)
{
    if(!result)
        return leave_verbatim(ctx, span, span_offset, out);
    out.append(written_span(ctx, *result));
    return true;
}

}

bool expand_span(subst_ctx &ctx, std::string_view raw, std::size_t dollar, std::string &out,
                 std::size_t &cursor, std::size_t base)
{
    const std::size_t span_offset = base + dollar;
    refine_span_column(ctx, span_offset);
    char opener = raw[dollar + 1];
    std::size_t close = opener == '{' ? find_expr_close(raw, dollar + 1)
                                      : find_cmd_close(raw, dollar + 1);
    if(close == std::string_view::npos)
        return fail_unterminated(ctx, opener, span_offset);
    if(!lexes_at(raw, close + 1))
        return refuse_follower(ctx, raw, close + 1, base);
    std::string_view inner = raw.substr(dollar + 2, close - dollar - 2);
    if(!write_span(ctx, resolve_span(ctx, opener, inner, span_offset), raw.substr(dollar, close - dollar + 1), span_offset, out))
        return false;
    cursor = close + 1;
    return true;
}

}
