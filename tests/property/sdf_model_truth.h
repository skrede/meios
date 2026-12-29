#ifndef HPP_GUARD_MEIOS_PROPERTY_SDF_MODEL_TRUTH_H
#define HPP_GUARD_MEIOS_PROPERTY_SDF_MODEL_TRUTH_H

#include "../unit/sdf_placement.h"

#include <rapidcheck.h>

#include <cmath>
#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <optional>

namespace
{

const placement still{{{{1.0, 0.0, 0.0}, {0.0, 1.0, 0.0}, {0.0, 0.0, 1.0}}}, {0.0, 0.0, 0.0}};

inline bool operator==(const placement &a, const placement &b)
{
    return a.turn == b.turn && a.shift.x == b.shift.x && a.shift.y == b.shift.y && a.shift.z == b.shift.z;
}

inline matrix transposed(const matrix &turn)
{
    matrix out{};
    for(std::size_t row = 0; row < 3; ++row)
        for(std::size_t col = 0; col < 3; ++col)
            out[row][col] = turn[col][row];
    return out;
}

// The place of inner in the frame outer, both given in one frame.
inline placement relative(const placement &outer, const placement &inner)
{
    if(outer == inner)
        return still;
    const matrix back = transposed(outer.turn);
    return {product(back, inner.turn), turned(back, {inner.shift.x - outer.shift.x, inner.shift.y - outer.shift.y, inner.shift.z - outer.shift.z})};
}

// Drawn at the full size, since a range starts out narrow in the first runs otherwise.
inline double drawn(double low, double high)
{
    constexpr std::int64_t steps = 1'000'000'000'000;
    return low + (high - low) * static_cast<double>(*rc::gen::resize(rc::kNominalSize, rc::gen::inRange<std::int64_t>(0, steps + 1))) / static_cast<double>(steps);
}

// The high end is left out.
inline std::size_t drawn_count(std::size_t low, std::size_t high)
{
    return *rc::gen::resize(rc::kNominalSize, rc::gen::inRange(low, high));
}

inline double drawn_angle()
{
    if(*rc::gen::arbitrary<bool>())
        return *rc::gen::element(-2.0, -1.0, 0.0, 1.0, 2.0) * std::numbers::pi / 2.0;
    return drawn(-std::numbers::pi, std::numbers::pi);
}

inline placement drawn_place()
{
    const matrix turn = turned_by({drawn_angle(), drawn_angle(), drawn_angle()});
    return {turn, {drawn(-100.0, 100.0), drawn(-100.0, 100.0), drawn(-100.0, 100.0)}};
}

// Often that of the other one, where the reader has nothing to compose.
inline placement drawn_near(const placement &other)
{
    return *rc::gen::element(true, false, false) ? other : drawn_place();
}

inline meios::vector3<double> drawn_direction()
{
    return turned(drawn_place().turn, {0.0, 0.0, 1.0});
}

// Every place is given in the model, and each frame goes by its number in the list of all.
struct frame_truth
{
    std::string name;
    placement place;
};

struct link_truth
{
    std::size_t at;
    placement visual;
    placement collision;
    placement inertial;
};

struct joint_truth
{
    std::size_t at;
    // The child link, or a frame on it.
    std::size_t end;
    std::string type;
    meios::vector3<double> axis;
    // Empty for the world.
    std::optional<std::size_t> parent;

    bool moves() const
    {
        return type != "fixed" && type != "ball";
    }
};

struct mark_truth
{
    std::size_t at;
    std::size_t attached;
};

constexpr std::size_t model_frame = 0;

struct model_truth
{
    std::optional<placement> pose;
    std::vector<frame_truth> frames;
    std::vector<link_truth> links;
    std::vector<joint_truth> joints;
    std::vector<mark_truth> marks;

    placement in_world(const placement &in_model) const
    {
        return pose ? composed(*pose, in_model) : in_model;
    }
};

inline void add_mark(model_truth &out, std::size_t attached)
{
    out.marks.push_back({out.frames.size(), attached});
    out.frames.push_back({"mark" + std::to_string(out.marks.size()), drawn_near(out.frames[attached].place)});
}

inline void add_joint(model_truth &out, std::optional<std::size_t> parent, std::size_t child)
{
    std::size_t end = child;
    if(*rc::gen::element(true, false, false))
    {
        end = out.frames.size();
        add_mark(out, child);
    }
    const std::string type = *rc::gen::element<std::string>("fixed", "ball", "revolute", "continuous", "prismatic");
    out.joints.push_back({out.frames.size(), end, type, drawn_direction(), parent});
    out.frames.push_back({"joint" + std::to_string(child), drawn_near(out.frames[end].place)});
}

inline void add_joints(model_truth &out)
{
    for(std::size_t child = 1; child <= out.links.size(); ++child)
    {
        const bool root = child == 1 || drawn_count(0, 6) == 0;
        if(!root)
            add_joint(out, drawn_count(1, child), child);
        else if(*rc::gen::arbitrary<bool>())
            add_joint(out, std::nullopt, child);
    }
}

// One tree or several, each of them free or held by the world.
inline model_truth drawn_model()
{
    model_truth out{*rc::gen::arbitrary<bool>() ? std::optional(drawn_place()) : std::nullopt, {{"__model__", still}}, {}, {}, {}};
    const std::size_t links = drawn_count(2, 13);
    for(std::size_t at = 1; at <= links; ++at)
    {
        const placement place = drawn_near(still);
        out.frames.push_back({"link" + std::to_string(at), place});
        out.links.push_back({at, drawn_near(place), drawn_near(place), drawn_near(place)});
    }
    add_joints(out);
    for(std::size_t left = drawn_count(0, 7); left > 0; --left)
        add_mark(out, drawn_count(0, out.frames.size()));
    return out;
}

}

#endif
