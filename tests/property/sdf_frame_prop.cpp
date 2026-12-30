#include "sdf_model_text.h"
#include "sdf_model_truth.h"

#include "../unit/sdf_fixture.h"
#include "../unit/sdf_placement.h"

#include <rapidcheck.h>
#include <catch2/catch_test_macros.hpp>

#include <map>
#include <cmath>
#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <algorithm>

namespace
{

constexpr double tolerance = 1e-9;

// Where the records of each link are measured from, by its name.
using link_places = std::map<std::string, placement>;

double apart(const meios::vector3<double> &a, const meios::vector3<double> &b)
{
    return std::hypot(a.x - b.x, a.y - b.y, a.z - b.z);
}

void check_place(const placement &found, const placement &truth)
{
    const double scale = std::max(1.0, std::hypot(truth.shift.x, truth.shift.y, truth.shift.z));
    RC_ASSERT(apart(found.shift, truth.shift) < tolerance * scale);
    RC_ASSERT(angle_between(found.turn, truth.turn) < tolerance);
}

sdf_reading read_model(const model_truth &truth)
{
    const std::string text = model_writer(truth).text();
    RC_LOG(text);
    sdf_reading out = read_sdf(text);
    for(const meios::captured_diagnostic &one : out.records)
        RC_LOG(one.message);
    RC_ASSERT(out.records.empty());
    RC_ASSERT(out.sink.joints.size() == truth.joints.size());
    RC_ASSERT(out.sink.frames.size() == truth.frames.size());
    return out;
}

// Goes from the roots down, as a consumer does, and takes every place from the records.
link_places composed_links(const sdf_recorder &sink, const model_truth &truth)
{
    link_places out{{"world", still}};
    for(const meios::floating_root<double> &one : sink.floating_roots)
        out.emplace(one.link, placed_by(one.initial));
    for(std::size_t round = 0; round < sink.joints.size(); ++round)
        for(const meios::joint<double> &one : sink.joints)
            if(const auto parent = out.find(one.parent); parent != out.end())
                out.emplace(one.child, composed(parent->second, placed_by(one.origin)));
    RC_ASSERT(out.size() == truth.links.size() + 1);
    return out;
}

template<typename Record>
Record named(const std::vector<Record> &all, const std::string &name)
{
    const auto found = std::ranges::find(all, name, &Record::name);
    RC_ASSERT(found != all.end());
    return *found;
}

void check_parts(const sdf_reading &out, const model_truth &truth)
{
    const link_places links = composed_links(out.sink, truth);
    for(const link_truth &one : truth.links)
    {
        const std::string name        = truth.frames[one.at].name;
        const meios::link<double> got = named(out.sink.links, name);
        const placement &from         = links.at(name);
        check_place(composed(from, placed_by(got.visuals.at(0).origin)), truth.in_world(one.visual));
        check_place(composed(from, placed_by(got.collisions.at(0).origin)), truth.in_world(one.collision));
        check_place(composed(from, placed_by(got.body.value().origin)), truth.in_world(one.inertial));
    }
}

void check_joints(const sdf_reading &out, const model_truth &truth)
{
    const link_places links = composed_links(out.sink, truth);
    for(const joint_truth &one : truth.joints)
    {
        const meios::joint<double> got = named(out.sink.joints, truth.frames[one.at].name);
        const placement &found         = links.at(got.child);
        const placement place          = truth.in_world(truth.frames[one.at].place);
        check_place(found, place);
        if(one.moves())
            RC_ASSERT(apart(turned(found.turn, got.axis), turned(truth.in_world(still).turn, one.axis)) < tolerance);
    }
}

void check_frames(const sdf_reading &out, const model_truth &truth)
{
    const link_places links = composed_links(out.sink, truth);
    for(const frame_truth &one : truth.frames)
    {
        const meios::frame<double> got = named(out.sink.frames, one.name);
        check_place(composed(links.at(got.body), placed_by(got.offset)), truth.in_world(one.place));
    }
}

// The text has each link on a line of its own.
void check_floating_roots(const sdf_reading &out, const model_truth &truth)
{
    link_places unheld;
    for(const link_truth &one : truth.links)
        if(std::ranges::count(out.sink.joints, truth.frames[one.at].name, &meios::joint<double>::child) == 0)
            unheld.emplace(truth.frames[one.at].name, truth.in_world(truth.frames[one.at].place));
    RC_ASSERT(out.sink.floating_roots.size() == unheld.size());
    std::int32_t above = 0;
    for(const meios::floating_root<double> &one : out.sink.floating_roots)
    {
        const std::int32_t line = one.origin_loc.value().line;
        RC_ASSERT(line > above);
        above = line;
        RC_ASSERT(unheld.contains(one.link));
        check_place(placed_by(one.initial), unheld.at(one.link));
    }
}

}

TEST_CASE("each link that no joint holds is a floating root, at its place in the world", "[sdf][property]")
{
    REQUIRE(rc::check("in document order, and no other link is",
                      []
                      {
                          const model_truth truth = drawn_model();
                          check_floating_roots(read_model(truth), truth);
                      }));
}

TEST_CASE("the origins composed along the joints lead to where the document has each part", "[sdf][property]")
{
    REQUIRE(rc::check("in free trees and in those the world holds",
                      []
                      {
                          const model_truth truth = drawn_model();
                          check_parts(read_model(truth), truth);
                      }));
}

TEST_CASE("the frames that poses are measured in change no place", "[sdf][property]")
{
    REQUIRE(rc::check("one model written twice",
                      []
                      {
                          const model_truth truth   = drawn_model();
                          const sdf_reading first   = read_model(truth);
                          const sdf_reading second  = read_model(truth);
                          const link_places places  = composed_links(first.sink, truth);
                          const link_places written = composed_links(second.sink, truth);
                          for(const auto &[name, place] : places)
                              check_place(written.at(name), place);
                          check_parts(first, truth);
                          check_parts(second, truth);
                      }));
}

TEST_CASE("a joint that stands elsewhere moves no part and no frame but its own", "[sdf][property]")
{
    REQUIRE(rc::check("one model with its joints in two places each",
                      []
                      {
                          model_truth truth = drawn_model();
                          check_frames(read_model(truth), truth);
                          for(const joint_truth &one : truth.joints)
                              truth.frames[one.at].place = drawn_place();
                          const sdf_reading moved = read_model(truth);
                          check_parts(moved, truth);
                          check_frames(moved, truth);
                      }));
}

TEST_CASE("a joint and its axis stand where the document has them", "[sdf][property]")
{
    REQUIRE(rc::check("in the frame that the origins lead to",
                      []
                      {
                          const model_truth truth = drawn_model();
                          check_joints(read_model(truth), truth);
                      }));
}
