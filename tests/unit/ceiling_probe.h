#ifndef HPP_GUARD_MEIOS_UNIT_CEILING_PROBE_H
#define HPP_GUARD_MEIOS_UNIT_CEILING_PROBE_H

#include "meios/xacro/eval_session.h"
#include "meios/xacro/substitution_detail.h"

#include <meios/xacro.h>

#include <meios/io/source_stack.h>

#include <meios/diagnostic/diagnostic_code.h>

#include <string>
#include <vector>
#include <cstddef>
#include <optional>
#include <functional>
#include <string_view>

namespace ceiling
{

struct recorder
{
    std::vector<std::string> messages;

    void operator()(meios::level lvl, const std::string &message)
    {
        if(lvl == meios::level::error)
            messages.push_back(message);
    }

    void operator()(meios::level lvl, const meios::source_location &, const std::string &message)
    {
        (*this)(lvl, message);
    }

    void operator()(meios::level lvl, meios::diagnostic_code, const meios::source_location &,
                    const std::string &message)
    {
        (*this)(lvl, message);
    }
};

struct outcome
{
    bool failed;
    std::string rendered;
    meios::eval_failure_kind kind;
    std::vector<std::string> messages;

    bool refused_on(std::string_view axis) const
    {
        return failed && kind == meios::eval_failure_kind::exhausted && messages.size() == 1
            && messages.front().find(axis) != std::string::npos;
    }
};

// A case configures its own session, so a ceiling can sit one unit under what the expression needs and the
// axis that answered can be read off the message.
inline outcome evaluate(std::string_view expression, meios::detail::eval_session &session)
{
    recorder heard;
    meios::log_sink_f sink{ std::ref(heard) };
    const meios::eval_scope scope;
    meios::core_evaluator evaluator;
    const meios::value result = evaluator.eval(expression, scope, sink, {}, session);
    return outcome{ evaluator.failed(), meios::render_scalar(result).value_or(std::string()),
                    evaluator.failure_kind(), heard.messages };
}

struct resolved
{
    bool survived;
    std::string text;
    std::vector<std::string> messages;
};

inline resolved substitute(std::string_view raw, meios::eval_policy policy, meios::detail::eval_session &session, const meios::eval_scope &scope = meios::eval_scope{})
{
    recorder heard;
    meios::log_sink_f sink{ std::ref(heard) };
    meios::source_stack sources;
    const meios::expected<meios::detail::refined_text, meios::expansion_error> out =
        meios::detail::substitute_refined(raw, scope, sources, "inline.xacro", policy, {}, session,
                                          sink, {});
    return resolved{ out.has_value(), out ? out->text : std::string(), heard.messages };
}

inline std::size_t admitted(std::size_t cost)
{
    return meios::default_expression_depth_ceiling / cost;
}

inline resolved resolve(const std::string &raw)
{
    const meios::evaluator_limits defaults;
    meios::detail::eval_session session(defaults);
    meios::eval_scope scope;
    scope.set("n", meios::value{std::string("n")});
    return substitute(raw, meios::eval_policy::fail, session, scope);
}

struct loaded
{
    bool rendered;
    std::optional<meios::diagnostic_code> refused;
    std::size_t errors;
};

inline loaded load(const std::string &document)
{
    recorder heard;
    meios::log_sink_f sink{std::ref(heard)};
    meios::eval_scope scope;
    meios::source_stack sources{};
    const meios::expected<meios::expansion, meios::expansion_error> out = meios::expand(document, scope, sources, "inline.xacro", meios::expansion_limits{}, sink);
    if(out)
        return loaded{true, std::nullopt, heard.messages.size()};
    return loaded{false, out.error().code, heard.messages.size()};
}

inline bool refused_on_depth(const loaded &out)
{
    return !out.rendered && out.refused == meios::diagnostic_code::expansion_budget_exceeded && out.errors == 1;
}

inline std::string nested_arguments(std::size_t levels)
{
    std::string text = "x";
    for(std::size_t at = 0; at < levels; ++at)
        text = "$(arg " + text + ")";
    return text;
}

// Each level reads one name bound to its own spelling, so the evaluator answers it without entering
// the grammar and every level costs exactly one nested scan.
inline std::string nested_expressions(std::size_t levels)
{
    std::string text = "n";
    for(std::size_t at = 0; at < levels; ++at)
        text = "${" + text + "}";
    return text;
}

// Property i reads property i + 1 through `${<open>p<i+1><close>}` and the last is bound to 1, so a
// document reading p0 resolves every deferred text in turn, each from inside the read before it.
inline std::string deferred_chain(std::size_t levels, std::string_view open = "", std::string_view close = "")
{
    std::string body;
    for(std::size_t at = 0; at < levels; ++at)
        body += "<xacro:property name=\"p" + std::to_string(at) + "\" value=\"${" + std::string(open) + "p"
              + std::to_string(at + 1) + std::string(close) + "}\"/>\n";
    body += "<xacro:property name=\"p" + std::to_string(levels) + "\" value=\"1\"/>\n<link name=\"${p0}\"/>\n";
    return "<robot name=\"r\" xmlns:xacro=\"http://www.ros.org/wiki/xacro\">\n" + body + "</robot>";
}

// Property 0 is bound to 0 and property i holds one container around property i - 1, so the last nests as deep as its
// number; the document's one link is named by the expression `asked`.
inline std::string wrapped_properties(std::size_t levels, std::string_view open, std::string_view close, std::string_view asked)
{
    std::string body = "<xacro:property name=\"p0\" value=\"0\"/>\n";
    for(std::size_t at = 1; at <= levels; ++at)
        body += "<xacro:property name=\"p" + std::to_string(at) + "\" value=\"${" + std::string(open) + "p"
              + std::to_string(at - 1) + std::string(close) + "}\"/>\n";
    body += "<link name=\"${" + std::string(asked) + "}\"/>\n";
    return "<robot name=\"r\" xmlns:xacro=\"http://www.ros.org/wiki/xacro\">\n" + body + "</robot>";
}

}

#endif
