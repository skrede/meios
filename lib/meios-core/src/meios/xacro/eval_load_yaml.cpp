#include "eval_parser.h"
#include "eval_session.h"
#include "eval_unit_operand.h"
#include "eval_xacro_helpers.h"

#include "meios/xacro/value.h"
#include "meios/xacro/eval_scope.h"
#include "meios/xacro/value_render.h"
#include "meios/xacro/core_evaluator.h"
#include "meios/xacro/text_resource_loader.h"

#include "meios/detail/article.h"

#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/diagnostic_code.h"

#include <string>
#include <optional>

namespace meios::detail
{
namespace
{

// eval_scope::parse_yaml has already reported its own cause, so the category is recorded without a second diagnostic.
// An absent capability and a declined construct are softenable, since a fuller backend reads either.
eval_failure_kind category_of(yaml_failure why)
{
    switch(why)
    {
        case yaml_failure::unavailable:
            return eval_failure_kind::unsupported;
        case yaml_failure::unsupported:
            return eval_failure_kind::unsupported;
        case yaml_failure::exhausted:
            return eval_failure_kind::exhausted;
        default:
            return eval_failure_kind::error;
    }
}

value refuse_parsed(parser &p, yaml_failure why)
{
    if(p.ok)
        p.failure = category_of(why);
    p.ok = false;
    return value{};
}

value refuse_unread(parser &p, const std::string &spec, text_resource_failure why)
{
    if(why == text_resource_failure::uncontained)
        return p.fail("the auxiliary document \"" + spec + "\" lies outside every directory that admits it", diagnostic_code::uncontained_asset);
    if(why == text_resource_failure::unreachable)
        return p.fail("cannot reach the auxiliary document \"" + spec + '"', diagnostic_code::unresolved_asset);
    report_exhausted(p.session, "the auxiliary document \"" + spec + "\" is larger than its loader's read ceiling; this load cannot continue", p.log, p.anchor);
    p.refuse_exhausted();
    return value{};
}

}

// The argument is an ordinary expression, so the vendor spelling, a package-locating command in a literal concatenated
// with a property, arrives as text; the scope's document-relative loader stays the only way to the bytes behind it.
value load_yaml_value(parser &p, const value &argument)
{
    if(p.session.operand_depth > 0)
        return p.fail("no auxiliary document is loaded inside a unit-tagged value");
    const std::optional<std::string> spec = argument.text();
    if(!spec)
        return p.fail("an auxiliary document is named by text, not by " + with_article(kind_name(argument.kind())));
    const text_resource_result bytes = p.scope.load_text(*spec);
    if(!bytes)
        return refuse_unread(p, *spec, bytes.error());
    const unit_operand_reader operands(p);
    const yaml_outcome parsed = p.scope.parse_yaml(*bytes, p.session.limits, p.session.counters, p.log, p.anchor, operands);
    if(!parsed.parsed)
        return refuse_parsed(p, parsed.failure);
    return *parsed.parsed;
}

}
