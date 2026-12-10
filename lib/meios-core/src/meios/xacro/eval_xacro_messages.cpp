#include "eval_parser.h"
#include "eval_call_arguments.h"
#include "eval_xacro_messages.h"

#include "meios/xacro/value.h"
#include "meios/xacro/eval_scope.h"
#include "meios/xacro/value_render.h"

#include "meios/detail/article.h"

#include "meios/diagnostic/level.h"

#include <string>
#include <vector>
#include <cstddef>
#include <optional>
#include <string_view>

namespace meios::detail
{
namespace
{

std::optional<std::string> joined_text(parser &p, const std::vector<value> &parts)
{
    std::string text;
    for(std::size_t at = 0; at < parts.size(); ++at)
    {
        const std::optional<std::string> part = render_scalar(parts[at]);
        if(!part)
        {
            p.fail_unsupported("writing " + with_article(kind_name(parts[at].kind())) + " as text takes its Python representation — use eval-python");
            return std::nullopt;
        }
        text += (at == 0 ? "" : " ") + *part;
    }
    return text;
}

bool collection(const value &one)
{
    return one.kind() == value_kind::sequence || one.kind() == value_kind::mapping;
}

// The text may also come as the keyword msg. Every other keyword is accepted and changes nothing here, as in xacro,
// except a color, which xacro looks up in a table and so refuses when it is a collection.
std::optional<std::vector<value>> message_parts(parser &p, const call_arguments &arguments, std::string_view spelling)
{
    std::vector<value> parts = arguments.positional;
    if(const std::optional<value> text = keyword_value(arguments, "msg"))
    {
        if(!parts.empty())
            return refused_call(p, std::string(spelling) + " receives its text twice, by position and as msg");
        parts.push_back(*text);
    }
    if(parts.empty())
        return refused_call(p, std::string(spelling) + " needs the text to write");
    const std::optional<value> color = keyword_value(arguments, "color");
    if(color && collection(*color))
        return refused_call(p, "a color is named by a scalar, not by " + with_article(kind_name(color->kind())));
    return parts;
}

value logged(parser &p, std::string_view spelling, level lvl)
{
    const std::optional<call_arguments> arguments = read_call_arguments(p, spelling);
    if(!arguments)
        return value{};
    const std::optional<std::vector<value>> parts = message_parts(p, *arguments, spelling);
    if(!parts)
        return value{};
    const std::optional<std::string> text = joined_text(p, *parts);
    if(!text)
        return value{};
    p.log.log(lvl, p.anchor, *text);
    return value{std::string()};
}

bool location_keyword(std::string_view name)
{
    return name == "print_location" || name == "file";
}

std::string document_named(const eval_scope &scope)
{
    if(scope.active_document().empty())
        return "a document read under no name";
    return scope.active_document().generic_string();
}

}

value logged_message(parser &p, std::string_view spelling)
{
    return logged(p, spelling, level::info);
}

value logged_warning(parser &p, std::string_view spelling)
{
    return logged(p, spelling, level::warn);
}

value logged_location(parser &p, std::string_view spelling)
{
    const std::optional<call_arguments> arguments = read_call_arguments(p, spelling);
    if(!arguments)
        return value{};
    if(!arguments->positional.empty())
        return p.fail(std::string(spelling) + " takes no positional argument");
    for(const auto &[name, given] : arguments->keywords)
        if(!location_keyword(name))
            return p.fail(std::string(spelling) + " has no parameter '" + name + "'");
    p.log.log(level::info, p.anchor, "the expansion reached this expression while reading " + document_named(p.scope));
    return value{std::string()};
}

value fatal_stop(parser &p, std::string_view spelling)
{
    const std::optional<call_arguments> arguments = read_call_arguments(p, spelling);
    if(!arguments)
        return value{};
    if(!arguments->keywords.empty())
        return p.fail(std::string(spelling) + " has no parameter '" + arguments->keywords.front().first + "'");
    const std::optional<std::string> text = joined_text(p, arguments->positional);
    if(!text)
        return value{};
    return p.fail("the document stopped its expansion with " + std::string(spelling) + (text->empty() ? std::string() : ": " + *text));
}

}
