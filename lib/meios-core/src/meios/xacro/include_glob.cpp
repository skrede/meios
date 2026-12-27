#include "glob_walk.h"
#include "glob_listing.h"
#include "include_glob.h"
#include "include_locate.h"
#include "include_routes.h"
#include "include_landing.h"
#include "include_optional.h"

#include "meios/diagnostic/level.h"
#include "meios/diagnostic/diagnostic_code.h"

#include <pugixml.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <optional>
#include <filesystem>

namespace meios::detail
{

namespace
{

struct judged_match
{
    std::string spelling;
    std::filesystem::path looked;
    beside_probe probe;
};

// xacro warns and includes nothing; an optional include is skipped with the note a missing file takes, and no warning.
bool unmatched(expand_ctx &ctx, pugi::xml_node in, const std::string &written)
{
    const std::string message = "xacro:include \"" + written + "\" matched no file";
    if(ctx.optional_include)
        return missing_include(ctx, in, message);
    ctx.log.log(level::warn, diagnostic_code::unmatched_include_glob, locate(ctx, in), message + "; nothing was included");
    return true;
}

std::optional<bool> refusal(expand_ctx &ctx, pugi::xml_node in, const judged_match &judged)
{
    if(judged.probe.cause)
        return refuse_probe(ctx, in, judged.spelling, judged.looked, *judged.probe.cause);
    if(judged.probe.uncontained)
        return refuse_uncontained(ctx, in, judged.spelling);
    return std::nullopt;
}

template<typename Judge, typename Enter>
bool include_glob(expand_ctx &ctx, pugi::xml_node in, const std::filesystem::path &base, const std::string &pattern, const std::string &written, const Judge &judge, const Enter &enter)
{
    const std::optional<std::vector<std::string>> matches = glob_walk(glob_listing(base, ctx.admitted.trees), pattern, [&ctx, in] { return ctx.charge_work(in); });
    if(!matches)
        return false;
    if(matches->empty())
        return unmatched(ctx, in, written);
    std::vector<judged_match> judged;
    for(const std::string &match : *matches)
        if(const std::optional<bool> refused = refusal(ctx, in, judged.emplace_back(judge(match))))
            return *refused;
    for(std::size_t at = 0; at < matches->size(); ++at)
        if(!enter((*matches)[at], judged[at].probe))
            return false;
    return true;
}

}

bool glob_beside(expand_ctx &ctx, pugi::xml_node in, const std::filesystem::path &anchor, const std::string &written, pugi::xml_node out)
{
    const auto judge = [&ctx, &anchor](const std::string &match) { return judged_match{ match, anchor / match, probe_anchor(ctx, anchor, match) }; };
    const auto enter = [&ctx, in, &anchor, out](const std::string &match, const beside_probe &probe)
    {
        bool escaped = false;
        return include_probed(ctx, in, anchor, normalize_relative(match, escaped), match, probe, false, out);
    };
    return include_glob(ctx, in, anchor, written, written, judge, enter);
}

bool glob_landing(expand_ctx &ctx, pugi::xml_node in, const include_target &target, pugi::xml_node out)
{
    const std::filesystem::path base = target.found ? target.found->located : target.landing.root_path();
    const auto matched = [&base, &target](const std::string &match) { return include_target{ {}, match, base / match, target.found }; };
    const auto judge   = [&ctx, &matched](const std::string &match)
    {
        const include_target each = matched(match);
        return judged_match{ each.landing.string(), each.landing, probe_landing(ctx, each, each.landing.string()) };
    };
    const auto enter = [&ctx, in, &matched, out](const std::string &match, const beside_probe &probe) { return enter_landed(ctx, in, probe, matched(match), out); };
    return include_glob(ctx, in, base, landing_pattern(target), target.landing.string(), judge, enter);
}

}
