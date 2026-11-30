#include "literal_read.h"
#include "structural_detail.h"
#include "substitution_detail.h"

#include "meios/xacro/value.h"
#include "meios/xacro/structural.h"
#include "meios/xacro/eval_policy.h"
#include "meios/xacro/substitution.h"

#include "meios/diagnostic/expansion_error.h"
#include "meios/diagnostic/source_location.h"

#include "meios/expected.h"

#include <pugixml.hpp>

#include <string>
#include <cstddef>
#include <optional>
#include <filesystem>
#include <string_view>

namespace meios::detail
{

std::optional<std::size_t> attr_dom_index(pugi::xml_node in, std::string_view name)
{
    std::size_t idx = 0;
    for(pugi::xml_attribute a : in.attributes())
    {
        if(std::string_view(a.name()) == name)
            return idx;
        ++idx;
    }
    return std::nullopt;
}

namespace
{

std::string substituted_text(expand_ctx &ctx, pugi::xml_node in, std::string_view raw,
                             const std::filesystem::path &document, eval_policy policy, bool &ok,
                             std::optional<std::size_t> attr_index)
{
    const source_location at = locate(ctx, in);
    const std::string_view host_text =
        ctx.origins.empty() ? std::string_view{} : ctx.origins.back().text;
    const expected<substitution, expansion_error> result =
        substitute_refined(raw, ctx.scope, ctx.sources, document, policy, ctx.backend,
                           ctx.session, ctx.log, at, in, host_text, attr_index);
    ok = result.has_value();
    if(!ok)
    {
        record_terminal(ctx, result.error());
        ctx.ok = false;
        return {};
    }
    return result->text;
}

value as_written(std::string_view text)
{
    return value{ std::string(text) };
}

// An exact ${...} binds the evaluated value with its type; anything else falls back to the
// text path, so mixed text still renders. `spelled` is the view of raw asked whether it is one
// span, so a nested refusal's offset still counts from the start of raw. A cleared ok is a
// terminal failure; an absent value with ok still set is a span a lenient policy retained,
// which binds as written.
value substituted(expand_ctx &ctx, pugi::xml_node in, std::string_view raw, std::string_view spelled,
                  const std::filesystem::path &document, eval_policy policy, bool &ok,
                  std::optional<std::size_t> attr_index, value (&bind_text)(std::string_view))
{
    const std::optional<std::string_view> inner = exact_expression(spelled);
    if(!inner)
    {
        const std::string text = substituted_text(ctx, in, raw, document, policy, ok, attr_index);
        return ok ? bind_text(text) : value{};
    }
    const std::size_t base = static_cast<std::size_t>(inner->data() - raw.data());
    const expected<std::optional<value>, expansion_error> bound =
        substitute_exact(*inner, base, ctx.scope, ctx.sources, document, policy, ctx.backend,
                         ctx.session, ctx.log, locate(ctx, in));
    ok = bound.has_value();
    if(!ok)
    {
        record_terminal(ctx, bound.error());
        ctx.ok = false;
        return value{};
    }
    return *bound ? **bound : bind_text(raw);
}

}

std::string substitute_attr(expand_ctx &ctx, pugi::xml_node in, std::string_view raw,
                            const std::filesystem::path &document, bool &ok,
                            std::optional<std::size_t> attr_index)
{
    return substituted_text(ctx, in, raw, document, ctx.mode, ok, attr_index);
}

value substitute_attr_value(expand_ctx &ctx, pugi::xml_node in, std::string_view raw,
                            const std::filesystem::path &document, bool &ok,
                            std::optional<std::size_t> attr_index)
{
    return read_literal(substituted(ctx, in, raw, raw, document, ctx.mode, ok, attr_index, as_written));
}

// An argument is bound in the substitution domain, where a written literal stays the characters
// that were written: what is stored is what text evaluation returns, which is the typed result
// only when the whole attribute is one expression and the text itself otherwise. Classifying that
// text here instead would make $(arg) of a boolean spelling render the Python casing into the
// document, where xacro renders the spelling back.
value substitute_arg_value(expand_ctx &ctx, pugi::xml_node in, std::string_view raw,
                           const std::filesystem::path &document, bool &ok,
                           std::optional<std::size_t> attr_index)
{
    return substituted(ctx, in, raw, raw, document, ctx.mode, ok, attr_index, as_written);
}

// A condition reads a padded span by what it yields, so only its trimmed text is asked whether it is one span.
value substitute_condition_value(expand_ctx &ctx, pugi::xml_node in, std::string_view raw,
                                 const std::filesystem::path &document, bool &ok,
                                 std::optional<std::size_t> attr_index)
{
    return substituted(ctx, in, raw, trim(raw), document, eval_policy::fail, ok, attr_index, as_written);
}

}
