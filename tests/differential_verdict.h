#ifndef HPP_GUARD_MEIOS_TESTS_DIFFERENTIAL_VERDICT_H
#define HPP_GUARD_MEIOS_TESTS_DIFFERENTIAL_VERDICT_H

#include "unit/oracle_records.h"

#include <tuple>
#include <string>
#include <vector>
#include <optional>
#include <algorithm>

namespace differential
{

// A missing verdict fails before any pass/fail count, so a selector that matched nothing cannot read as coverage.
inline std::optional<std::string> first_missing_verdict(const std::vector<oracle::row> &inventory,
                                                         const std::vector<std::string> &seen_ids)
{
    for(const oracle::row &entry : inventory)
    {
        if(entry.fields.empty())
            continue;
        const std::string &id = entry.fields.front();
        bool found = false;
        for(const std::string &seen : seen_ids)
        {
            if(seen == id)
            {
                found = true;
                break;
            }
        }
        if(!found)
            return id;
    }
    return std::nullopt;
}

// Exact text, not the id alone, so a known id cannot mask a changed, unrelated disagreement.
inline bool matches_manifest(const std::vector<oracle::row> &manifest, const std::string &id,
                             const std::string &observed_upstream,
                             const std::string &observed_meios, std::string &detail)
{
    for(const oracle::row &entry : manifest)
    {
        if(entry.fields.size() < 3 || entry.fields[0] != id)
            continue;
        if(entry.fields[1] == observed_upstream && entry.fields[2] == observed_meios)
            return true;
        detail = "divergence manifest entry '" + id + "' recorded upstream='" + entry.fields[1]
               + "' meios='" + entry.fields[2] + "', but this run observed upstream='"
               + observed_upstream + "' meios='" + observed_meios + "'";
        return false;
    }
    detail = "divergence '" + id + "' (upstream='" + observed_upstream + "', meios='"
           + observed_meios + "') is not listed in the divergence manifest";
    return false;
}

// A listed entry that stopped reproducing is a suppression, not a reviewed divergence, and fails as an
// unlisted one does.
inline std::vector<std::string> stale_manifest_entries(
    const std::vector<oracle::row> &manifest,
    const std::vector<std::tuple<std::string, std::string, std::string>> &observed)
{
    std::vector<std::string> stale;
    for(const oracle::row &entry : manifest)
    {
        if(entry.fields.size() < 3)
            continue;
        const std::tuple<std::string, std::string, std::string> triple{ entry.fields[0],
                                                                        entry.fields[1],
                                                                        entry.fields[2] };
        if(std::ranges::find(observed, triple) == observed.end())
            stale.push_back(entry.fields[0]);
    }
    return stale;
}

}

#endif
