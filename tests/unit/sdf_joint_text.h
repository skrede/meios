#ifndef HPP_GUARD_MEIOS_UNIT_SDF_JOINT_TEXT_H
#define HPP_GUARD_MEIOS_UNIT_SDF_JOINT_TEXT_H

#include "sdf_fixture.h"

#include <catch2/catch_test_macros.hpp>

#include <set>
#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <sstream>
#include <algorithm>

namespace
{

using names = std::vector<std::string>;

// So many links or joints that work which grows with their square does not end within the time limit of a test.
constexpr std::size_t many = 100000;

inline std::string link_text(const std::string &name, const std::string &body = {})
{
    return "<link name=\"" + name + "\">" + body + "</link>";
}

inline std::string on_one_line(const std::string &name, const std::string &parent, const std::string &child, const std::string &type = "fixed", const std::string &body = {})
{
    return "<joint name=\"" + name + "\" type=\"" + type + "\"><parent>" + parent + "</parent><child>" + child + "</child>" + body + "</joint>";
}

inline std::string numbered(const std::string &letter, std::size_t count)
{
    std::string out;
    for(std::size_t at = 0; at < count; ++at)
        out += link_text(letter + std::to_string(at));
    return out;
}

// Each word is a joint, named by the word, from the link of its first letter to that of its second one. A w is the world. The
// joints begin on line 2 and have a line each.
inline std::string joined(const std::string &words, const std::string &posed = {})
{
    const auto named = [](char letter) { return letter == 'w' ? std::string("world") : std::string(1, letter); };
    std::set<char> met{'w'};
    std::string links;
    std::string joints;
    std::istringstream in(words);
    for(std::string word; in >> word;)
    {
        for(const char letter : {word[0], word[1]})
            links += met.insert(letter).second ? link_text(named(letter)) : "";
        joints += '\n' + on_one_line(word, named(word[0]), named(word[1]));
    }
    return in_model(posed + links + joints);
}

const std::string loop_mark = "<physics><simbody><must_be_loop_joint>true</must_be_loop_joint></simbody></physics>";

inline std::string with_marks(std::string text, const names &joints, const std::string &mark = loop_mark)
{
    for(const std::string &one : joints)
        text.insert(text.find("</joint>", text.find("<joint name=\"" + one + '"')), mark);
    return text;
}

// The line of the mark in each of the joints.
inline std::vector<std::int32_t> mark_lines(const std::string &text, const names &joints)
{
    std::vector<std::int32_t> lines;
    for(const std::string &one : joints)
    {
        const std::size_t at = text.find("<must_be_loop_joint", text.find("<joint name=\"" + one + '"'));
        lines.push_back(static_cast<std::int32_t>(1 + std::count(text.begin(), text.begin() + static_cast<std::ptrdiff_t>(at), '\n')));
    }
    return lines;
}

inline std::vector<std::int32_t> lines_of(const sdf_reading &out)
{
    std::vector<std::int32_t> lines;
    for(const meios::captured_diagnostic &one : out.records)
        lines.push_back(one.loc.line);
    return lines;
}

// The joints that close loops, and the links that float.
struct cut
{
    names closing;
    names floating;

    bool operator==(const cut &) const = default;
};

// Holds on the way that the joints which close loops come last, and that a constraint comes for each, in the same order.
inline cut cut_of(const sdf_reading &out)
{
    CHECK(out.records.empty());
    CHECK(out.claims == meios::all_claims);
    CHECK(std::ranges::is_sorted(out.sink.joints, {}, &meios::joint<double>::closes_loop));
    names loops;
    cut found;
    for(const meios::loop_constraint<double> &one : out.sink.loops)
        loops.push_back(one.joint);
    for(const meios::joint<double> &one : out.sink.joints)
        if(one.closes_loop)
            found.closing.push_back(one.name);
    CHECK(loops == found.closing);
    for(const meios::floating_root<double> &one : out.sink.floating_roots)
        found.floating.push_back(one.link);
    return found;
}

inline cut cut_of(const std::string &words)
{
    CAPTURE(words);
    return cut_of(read_sdf(joined(words)));
}

}

#endif
