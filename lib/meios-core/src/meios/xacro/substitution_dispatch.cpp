#include "substitution_lex.h"
#include "substitution_find.h"
#include "substitution_detail.h"
#include "eval_collection_text.h"

#include "meios/xacro/value.h"
#include "meios/xacro/eval_scope.h"
#include "meios/xacro/value_render.h"

#include "meios/io/directory_source.h"

#include "meios/detail/article.h"

#include "meios/diagnostic/level.h"
#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/diagnostic_code.h"

#include <string>
#include <cstdlib>
#include <utility>
#include <optional>
#include <filesystem>
#include <string_view>
#include <system_error>

namespace meios
{

namespace detail
{

namespace
{

// A command's words are separated with split(' ') and the empty fields dropped, so a tab is part of
// a word.
std::string_view strip_spaces(std::string_view text)
{
    const std::size_t begin = text.find_first_not_of(' ');
    if(begin == std::string_view::npos)
        return {};
    return text.substr(begin, text.find_last_not_of(' ') - begin + 1);
}

std::pair<std::string_view, std::string_view> split_first(std::string_view text)
{
    const std::size_t space = text.find(' ');
    if(space == std::string_view::npos)
        return { text, {} };
    return { text.substr(0, space), strip_spaces(text.substr(space)) };
}

std::string joined_words(std::string_view text)
{
    std::string joined;
    std::pair<std::string_view, std::string_view> parts = split_first(strip_spaces(text));
    while(!parts.first.empty())
    {
        if(!joined.empty())
            joined += ' ';
        joined += parts.first;
        parts = split_first(parts.second);
    }
    return joined;
}

std::optional<std::string> fail(subst_ctx &ctx, diagnostic_code code, const std::string &message)
{
    refuse_terminal(ctx, code, message);
    return std::nullopt;
}

void note_env_read(subst_ctx &ctx, std::string_view name)
{
    ctx.log.log(level::info, "read of environment variable \"" + std::string(name) + '"');
}

std::optional<std::string> bound_arg(subst_ctx &ctx, std::string_view name, const value &bound)
{
    ctx.kept_source        = ctx.kept_source || bound.is_kept_source();
    container_text written = python_text(ctx.session, bound, ctx.log, ctx.at);
    if(written.failure == eval_failure_kind::unsupported)
        return fail(ctx, diagnostic_code::unresolved_arg, "$(arg " + std::string(name) + ") holds " + with_article(kind_name(bound.kind())) + ' ' + written.refusal);
    if(written.failure == eval_failure_kind::exhausted)
        refuse_recorded(ctx, *ctx.session.terminal);
    return std::move(written.text);
}

std::optional<std::string> cmd_arg(subst_ctx &ctx, std::string_view rest)
{
    std::pair<std::string_view, std::string_view> parts = split_first(rest);
    if(parts.first.empty())
        return fail(ctx, diagnostic_code::unresolved_arg, "$(arg) requires an argument name");
    if(!parts.second.empty())
        return fail(ctx, diagnostic_code::unresolved_arg, "$(arg) takes one argument name, but was given \"" + std::string(rest) + '"');
    const std::optional<value> bound = ctx.scope.arguments().lookup(parts.first);
    if(bound)
        return bound_arg(ctx, parts.first, *bound);
    return fail(ctx, diagnostic_code::unresolved_arg, "$(arg " + std::string(parts.first) + ") has no value here: no caller supplied it, "
                "and no declaration the expansion has reached gives it a default");
}

std::optional<std::string> cmd_env(subst_ctx &ctx, std::string_view rest)
{
    std::pair<std::string_view, std::string_view> parts = split_first(rest);
    if(parts.first.empty())
        return fail(ctx, diagnostic_code::unresolved_env, "$(env) requires a variable name");
    if(!parts.second.empty())
        return fail(ctx, diagnostic_code::unresolved_env, "$(env " + std::string(parts.first) + ") takes one variable name, but was also given \"" + std::string(parts.second) + '"');
    note_env_read(ctx, parts.first);
    const char *value = std::getenv(std::string(parts.first).c_str());
    if(value == nullptr)
        return fail(ctx, diagnostic_code::unresolved_env,
                    "$(env " + std::string(parts.first) + ") is not set in the environment");
    return std::string(value);
}

std::optional<std::string> cmd_optenv(subst_ctx &ctx, std::string_view rest)
{
    std::pair<std::string_view, std::string_view> parts = split_first(rest);
    if(parts.first.empty())
        return fail(ctx, diagnostic_code::unresolved_env, "$(optenv) requires a variable name");
    note_env_read(ctx, parts.first);
    const char *value = std::getenv(std::string(parts.first).c_str());
    if(value != nullptr)
        return std::string(value);
    return joined_words(parts.second);
}

std::optional<std::string> as_written(subst_ctx &, std::string_view)
{
    return std::string("$()");
}

// The working directory is process state, so its read is logged as an environment read is.
std::optional<std::string> cmd_cwd(subst_ctx &ctx, std::string_view)
{
    ctx.log.log(level::info, "read of the working directory");
    std::error_code ec;
    const std::filesystem::path here = std::filesystem::current_path(ec);
    if(ec)
        return fail(ctx, diagnostic_code::unresolved_env, "$(cwd) cannot read the working directory: " + ec.message());
    return here.generic_string();
}

std::optional<std::string> cmd_dirname(subst_ctx &ctx)
{
    if(ctx.document.empty())
        return fail(ctx, diagnostic_code::unknown_substitution, "$(dirname) has no directory to name: the document was expanded without a file name");
    if(ctx.session.served_as_bytes.contains(ctx.document))
        return fail(ctx, diagnostic_code::unknown_substitution, "$(dirname) has no directory to name: the document is served as bytes; name a file of its package as package://<package>/<path>");
    return absolute_base(ctx.document).lexically_normal().parent_path().generic_string();
}

std::optional<std::string> cmd_eval(subst_ctx &ctx, std::string_view inner)
{
    return eval_command(ctx, inner.substr(5));
}

using exact_command = std::optional<std::string> (*)(subst_ctx &, std::string_view);

// These forms are matched on the text as written, before the word split strips its spaces, so any
// other spelling of these commands reaches the split and refuses as an unknown command.
exact_command exact_form(std::string_view inner)
{
    if(inner.empty())
        return as_written;
    if(inner == "cwd")
        return cmd_cwd;
    if(names_evaluation(inner))
        return cmd_eval;
    return nullptr;
}

}

std::optional<std::string> dispatch(subst_ctx &ctx, std::string_view inner)
{
    if(const exact_command exact = exact_form(inner))
        return exact(ctx, inner);
    std::pair<std::string_view, std::string_view> parts = split_first(strip_spaces(inner));
    std::string_view cmd = parts.first;
    if(cmd == "find")
        return cmd_find(ctx, parts.second);
    if(cmd == "arg")
        return cmd_arg(ctx, parts.second);
    if(cmd == "dirname")
        return cmd_dirname(ctx);
    if(cmd == "env")
        return cmd_env(ctx, parts.second);
    if(cmd == "optenv")
        return cmd_optenv(ctx, parts.second);
    return fail(ctx, diagnostic_code::unknown_substitution,
                "unknown substitution command $(" + std::string(cmd) + ")");
}

}

}
