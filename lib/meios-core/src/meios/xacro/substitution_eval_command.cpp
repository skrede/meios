#include "lexer.h"
#include "reference_names.h"
#include "substitution_lex.h"
#include "argument_conversion.h"
#include "substitution_detail.h"

#include "meios/xacro/value.h"
#include "meios/xacro/eval_scope.h"
#include "meios/xacro/value_render.h"

#include "meios/detail/article.h"

#include "meios/diagnostic/diagnostic_code.h"

#include <string>
#include <cstddef>
#include <optional>
#include <string_view>

namespace meios::detail
{

namespace
{

// As in xacro 2.1.1's substitution_args._eval, these resolve before an argument, beside the mathematics names, so an
// argument named like one is shadowed.
constexpr std::string_view command_names[] = {"arg", "dirname", "env", "optenv", "find", "true", "false", "True", "False"};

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

// Empty when the name is bound or names no argument the command reads; otherwise why it is not. The command binds the
// mathematics names bare and neither of xacro's two global namespaces, so a head naming one refuses here.
std::optional<std::string> bind_read(const eval_scope &scope, eval_scope &over, std::string_view name)
{
    const std::optional<value> bound = scope.arguments().lookup(name);
    if(!bound && listed(global_heads, name))
        return "the evaluation command binds no '" + std::string(name) + "' namespace";
    if(!bound || listed(command_names, name) || listed(mathematics_names, name))
        return std::nullopt;
    const std::string quoted              = "the evaluation command reads the argument '" + std::string(name) + "'";
    const std::optional<std::string> text = render_scalar(*bound);
    if(!text)
        return quoted + ", which holds " + with_article(kind_name(bound->kind())) + " and has no text form to convert";
    const std::optional<value> read = converted_argument(*text);
    if(!read)
        return quoted + ", whose number " + *text + " is outside the range this evaluator carries";
    over.set(name, *read);
    return std::nullopt;
}

}

// Evaluated over the argument table with no property visible; a blank body or a double underscore refuses before
// anything is evaluated.
std::optional<std::string> eval_command(subst_ctx &ctx, std::string_view body)
{
    if(body.find_first_not_of(" \t\n\v\f\r") == std::string_view::npos)
        return refuse(ctx, "the evaluation command has no expression");
    if(body.find("__") != std::string_view::npos)
        return refuse(ctx, "the evaluation command's body holds a double underscore '__', which the body may not");
    eval_scope over;
    bind_reference_names(over);
    for(const token &one : tokenize(body))
    {
        const std::optional<std::string> refused = one.kind == token_kind::name ? bind_read(ctx.scope, over, name_of(one)) : std::nullopt;
        if(refused)
            return refuse(ctx, *refused);
    }
    return eval_expr(ctx, body, over);
}

}
