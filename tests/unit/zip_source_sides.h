#ifndef HPP_GUARD_MEIOS_UNIT_ZIP_SOURCE_SIDES_H
#define HPP_GUARD_MEIOS_UNIT_ZIP_SOURCE_SIDES_H

#include "record_leaves.h"
#include "zip_source_sweep.h"
#include "xacro_include_tree.h"
#include "zip_source_fixture.h"
#include "load_asset_places_fixture.h"
#include "load_served_document_fixture.h"

#include <meios/source_zip/zip_layout.h>
#include <meios/source_zip/zip_source.h>

#include <catch2/catch_test_macros.hpp>

#include <set>
#include <string>
#include <vector>
#include <cstddef>
#include <utility>

// Two loads of one description from different places, compared by every member of every record.
namespace zip_source_sides
{

using record_leaves::leaf;
using record_leaves::leaf_kind;

// A column counts in the text that was read. After an expansion that text spells out a package's directory, whose length
// differs from place to place.
enum class columns
{
    equal,
    may_differ
};

struct side
{
    asset_places_fixture::attempt made;
    // Every spelling of what stands before a package's name in a location, and in a path on disk.
    std::vector<std::string> shown;
    std::vector<std::string> roots;
};

// Adds the archive to the stack as one layer for each layout, and gives every spelling of where they serve from.
inline std::vector<std::string> opened_into(served_document_fixture::layered &stack, const include_tree::tree &held, const std::string &archive,
                                            const std::vector<meios::zip_layout> &mode)
{
    std::vector<std::string> roots;
    for(const meios::zip_layout &layout : mode)
    {
        meios::zip_source zip = zip_source_fixture::opened(held, archive, layout, stack.log());
        for(const std::string &spelled : zip_source_sweep::spellings(zip_source_fixture::tree_of(zip)))
            roots.push_back(spelled);
        stack.source(std::move(zip));
    }
    return roots;
}

inline bool starts_with_one(const std::string &text, const std::vector<std::string> &prefixes)
{
    return zip_source_sweep::without(text, prefixes) != asset_places_fixture::slashed(text);
}

inline bool same_below(const std::string &other, const std::vector<std::string> &after, const std::string &plain, const std::vector<std::string> &before)
{
    return starts_with_one(plain, before) && starts_with_one(other, after) && zip_source_sweep::without(other, after) == zip_source_sweep::without(plain, before);
}

inline std::string without_column(const std::string &location)
{
    return location.substr(0, location.rfind(':'));
}

// Only these kinds may differ, each in its own way; a plain value never does.
inline bool differs_as_it_may(const side &other, const std::string &found, const side &directory, const leaf &plain, columns counted)
{
    switch(plain.kind)
    {
        case leaf_kind::location:
            if(counted == columns::equal)
                return same_below(found, other.shown, plain.text, directory.shown);
            return same_below(without_column(found), other.shown, without_column(plain.text), directory.shown);
        case leaf_kind::file:
            return same_below(found, other.roots, plain.text, directory.roots) && include_tree::read_file(found) == include_tree::read_file(plain.text);
        case leaf_kind::reference:
            return same_below(found, {"package://"}, plain.text, directory.roots);
        case leaf_kind::foreign:
            return same_below(found, other.roots, plain.text, directory.roots);
        case leaf_kind::value:
            break;
    }
    return false;
}

inline bool agree(const side &other, const leaf &found, const side &directory, const leaf &plain, columns counted)
{
    if(found.at != plain.at || found.kind != plain.kind)
        return false;
    if(found.text != plain.text)
        return differs_as_it_may(other, found.text, directory, plain, counted);
    return plain.kind != leaf_kind::location && plain.kind != leaf_kind::file;
}

struct comparison
{
    // The leaves in which the two sides say different things.
    std::vector<leaf> wrong;
    std::set<leaf_kind> differing;
};

inline comparison judged(const side &other, const side &directory, columns counted)
{
    const record_leaves::leaves found = record_leaves::leaves_of(other.made.loaded->robot);
    const record_leaves::leaves plain = record_leaves::leaves_of(directory.made.loaded->robot);
    REQUIRE(found.size() == plain.size());
    comparison out;
    for(std::size_t at = 0; at < plain.size(); ++at)
    {
        if(!agree(other, found[at], directory, plain[at], counted))
            out.wrong.push_back({plain[at].at, plain[at].kind, found[at].at + ": '" + found[at].text + "' for '" + plain[at].text + '\''});
        if(found[at].text != plain[at].text)
            out.differing.insert(plain[at].kind);
    }
    return out;
}

inline std::set<leaf_kind> compared(const side &other, const side &directory, columns counted)
{
    const comparison out = judged(other, directory, counted);
    for(const leaf &one : out.wrong)
        FAIL_CHECK(one.at << ": " << one.text);
    return out.differing;
}

}

#endif
