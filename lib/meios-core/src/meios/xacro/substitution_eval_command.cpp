#include "lexer.h"
#include "reference_names.h"
#include "substitution_lex.h"
#include "argument_conversion.h"
#include "substitution_detail.h"
#include "eval_collection_text.h"

#include "meios/xacro/value.h"
#include "meios/xacro/eval_scope.h"
#include "meios/xacro/value_render.h"

#include "meios/xacro/detail/text_form.h"

#include "meios/detail/article.h"

#include "meios/diagnostic/diagnostic_code.h"

#include <string>
#include <vector>
#include <cstddef>
#include <optional>
#include <string_view>

namespace meios::detail
{

namespace
{

// As in xacro 2.1.1's substitution_args._eval, these resolve before an argument, beside the mathematics names, so an
// argument named like one is shadowed.
constexpr std::string_view command_functions[] = {"arg", "dirname", "env", "optenv", "find"};
constexpr std::string_view command_constants[] = {"true", "false", "True", "False"};

void bind_reference_names(eval_scope &over)
{
    over.set("true", value{true});
    over.set("True", value{true});
    over.set("false", value{false});
    over.set("False", value{false});
    for(const global_constant &constant : global_constants)
        over.set(constant.name, value{constant.number});
}

std::optional<std::string> refuse(subst_ctx &ctx, const std::string &message)
{
    refuse_terminal(ctx, diagnostic_code::expression_error, message);
    return std::nullopt;
}

// True when the name is bound or names no argument the command reads; otherwise the refusal is recorded. The command
// binds the mathematics names bare and none of xacro's global namespaces, so a name naming one refuses here.
bool bind_read(subst_ctx &ctx, eval_scope &over, std::string_view name)
{
    const std::optional<value> bound = ctx.scope.arguments().lookup(name);
    if(!bound && listed(global_namespaces, name))
        return refuse_terminal(ctx, diagnostic_code::expression_error, "the evaluation command binds no '" + std::string(name) + "' namespace");
    if(!bound || listed(command_functions, name) || listed(command_constants, name) || listed(mathematics_names, name))
        return true;
    if(bound->is_kept_source())
    {
        over.set(name, *bound);
        return true;
    }
    const container_text written = python_text(ctx.session, *bound, ctx.log, ctx.at);
    if(written.failure == eval_failure_kind::exhausted)
        return refuse_recorded(ctx, *ctx.session.terminal);
    const std::string quoted = "the evaluation command reads the argument '" + std::string(name) + "'";
    if(!written.text)
        return refuse_terminal(ctx, diagnostic_code::expression_error, quoted + ", which holds " + with_article(kind_name(bound->kind())) + ' ' + written.refusal);
    const std::optional<value> read = converted_argument(*written.text);
    if(!read)
        return refuse_terminal(ctx, diagnostic_code::expression_error, quoted + ", whose number " + *written.text + " is outside the range this evaluator carries");
    over.set(name, *read);
    return true;
}

std::optional<std::string> uncalled_function(const std::vector<token> &tokens, std::size_t at)
{
    const token &one = tokens[at];
    if(one.kind != token_kind::name || !listed(command_functions, name_of(one)))
        return std::nullopt;
    if(tokens[at + 1].kind == token_kind::lparen || (at > 0 && tokens[at - 1].kind == token_kind::dot))
        return std::nullopt;
    return named_without_text(name_of(one), "a function") + "; call it with its arguments";
}

}

// Evaluated over the argument table with no property visible; a blank body or a double underscore refuses before
// anything is evaluated.
std::optional<std::string> eval_command(subst_ctx &ctx, std::string_view body)
{
    if(refuse_spliced_source(ctx))
        return std::nullopt;
    if(body.find_first_not_of(" \t\n\v\f\r") == std::string_view::npos)
        return refuse(ctx, "the evaluation command has no expression");
    if(body.find("__") != std::string_view::npos)
        return refuse(ctx, "the evaluation command's body holds a double underscore '__', which the body may not");
    eval_scope over;
    bind_reference_names(over);
    const std::vector<token> tokens = tokenize(body, past_unread_literal::read_on);
    for(std::size_t at = 0; at < tokens.size(); ++at)
    {
        if(const std::optional<std::string> refused = uncalled_function(tokens, at))
            return refuse(ctx, *refused);
        if(tokens[at].kind == token_kind::name && !bind_read(ctx, over, name_of(tokens[at])))
            return std::nullopt;
    }
    return eval_expr(ctx, body, over);
}

}
