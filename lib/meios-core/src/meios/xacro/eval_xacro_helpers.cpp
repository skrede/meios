#include "eval_parser.h"
#include "eval_equality.h"
#include "reference_names.h"
#include "eval_numeric_ops.h"
#include "eval_xacro_helpers.h"
#include "eval_xacro_messages.h"
#include "eval_collection_text.h"

#include "meios/xacro/value.h"
#include "meios/xacro/eval_scope.h"
#include "meios/xacro/value_render.h"

#include "meios/xacro/detail/text_form.h"

#include "meios/io/directory_source.h"

#include "meios/detail/article.h"

#include "meios/diagnostic/diagnostic_code.h"

#include <string>
#include <optional>
#include <algorithm>
#include <filesystem>
#include <string_view>

namespace meios::detail
{
namespace
{

using helper_read = value (*)(parser &, const value &);

using helper_call = value (*)(parser &, std::string_view);

template<helper_read read>
value single(parser &p, std::string_view spelling)
{
    if(!p.accept(token_kind::lparen))
        return p.fail(named_without_text(spelling, "a function") + "; call it with its arguments");
    const value argument = parse_ternary(p);
    if(!p.ok)
        return value{};
    if(!p.accept(token_kind::rparen))
        return p.fail(std::string(spelling) + " takes one argument here");
    return read(p, argument);
}

struct xacro_helper
{
    std::string_view name;
    helper_call call;
};

constexpr xacro_helper helpers[] = {{"load_yaml", single<load_yaml_value>},
                                    {"arg", single<argument_text>},
                                    {"abs_filename", single<joined_filename>},
                                    {"dotify", single<dotted_mapping>},
                                    {"message", logged_message},
                                    {"warning", logged_warning},
                                    {"error", logged_warning},
                                    {"print_location", logged_location},
                                    {"fatal", fatal_stop},
                                    {"tokenize", tokenized_text}};

constexpr std::string_view bare_helpers[] = {"load_yaml", "abs_filename", "dotify"};

helper_call call_of(std::string_view name)
{
    const xacro_helper *found = std::ranges::find(helpers, name, &xacro_helper::name);
    return found == std::ranges::end(helpers) ? nullptr : found->call;
}

bool locates_package(std::string_view spec)
{
    return spec.starts_with("package://") || spec.starts_with("$(find ");
}

// The reader resolves a relative name an unnamed document reads beside the configured directory, so a name joined
// here lands where a read of it would.
std::filesystem::path document_directory(const eval_scope &scope)
{
    if(scope.active_document().empty())
        return absolute_base(scope.unnamed_document_directory());
    return absolute_base(scope.active_document()).parent_path();
}

}

bool xacro_helper_named(std::string_view member)
{
    return call_of(member) != nullptr;
}

bool bare_helper_named(std::string_view name)
{
    return listed(bare_helpers, name);
}

value xacro_helper_member(parser &p, std::string_view member)
{
    return call_of(member)(p, "xacro." + std::string(member));
}

value bare_helper_call(parser &p, std::string_view name)
{
    return call_of(name)(p, name);
}

// The argument's text as the caller or its default wrote it: unlike the evaluation command, this helper never reads a
// number out of it.
value argument_text(parser &p, const value &argument)
{
    const std::optional<std::string> name = argument.text();
    if(!name)
        return p.fail("an argument is named by text, not by " + with_article(kind_name(argument.kind())));
    const std::optional<value> bound = p.scope.arguments().lookup(*name);
    if(!bound)
        return p.fail("the argument '" + *name + "' has no value here: no caller supplied it, and no declaration the expansion has reached gives it a default",
                      diagnostic_code::unresolved_arg);
    if(refuses_kept_source(p, *name, *bound))
        return value{};
    const std::optional<std::string> text = python_text(p, *bound, "the argument '" + *name + "' holds ");
    if(!text)
        return value{};
    return holds_container(*bound) ? value{*text} : text_result(p, *text);
}

// Joining opens nothing, so the containment of whatever later reads the name is untouched.
value joined_filename(parser &p, const value &argument)
{
    const std::optional<std::string> spec = argument.text();
    if(!spec)
        return p.fail("a file name is text, not " + with_article(kind_name(argument.kind())));
    if(locates_package(*spec))
        return p.fail_unsupported("'" + *spec + "' locates a file in a package rather than beside the document, so abs_filename does not join it");
    const std::filesystem::path spelled(*spec);
    if(spelled.is_absolute())
        return text_result(p, *spec);
    if(p.scope.active_document_served_as_bytes())
        return p.fail("a document served as bytes has no directory to join '" + *spec + "' with; name a file of its package as package://<package>/<path>");
    const std::filesystem::path base = document_directory(p.scope);
    if(base.empty())
        return p.fail("a document read under no name has no directory to join '" + *spec + "' with");
    return text_result(p, (base / spelled).generic_string());
}

}
