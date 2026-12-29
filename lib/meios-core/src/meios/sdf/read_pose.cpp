#include "walk.h"
#include "classify.h"
#include "sdf_detail.h"

#include "meios/urdf/urdf_detail.h"

#include "meios/xacro/xml_name.h"

#include "meios/records/authored_pose.h"

#include "meios/math/rotations.h"

#include "meios/detail/foreign_capture.h"

#include "meios/diagnostic/diagnostic_code.h"

#include <pugixml.hpp>

#include <span>
#include <cmath>
#include <string>
#include <vector>
#include <cstddef>
#include <variant>
#include <optional>
#include <algorithm>
#include <string_view>

namespace meios::detail
{

namespace
{

constexpr std::size_t euler_count      = 6;
constexpr std::size_t quaternion_count = 7;

bool refuse_pose(pugi::xml_node pose, diagnostic_code code, const std::string &fault, const sdf_input &in)
{
    bool ok = true;
    report_structural(in.ctx, in.at(pose), code, "the <pose> of " + sdf_placed(pose.parent()) + ' ' + fault, ok);
    return ok;
}

bool all_zero(std::span<const double> numbers)
{
    return std::ranges::all_of(numbers, [](double one) { return one == 0.0; });
}

// Empty for a format the specification does not name.
std::optional<std::size_t> pose_count(pugi::xml_node pose)
{
    const std::string_view format = trim_xml_space(pose.attribute("rotation_format").value());
    if(format.empty() || format == "euler_rpy")
        return euler_count;
    return format == "quat_xyzw" ? std::optional<std::size_t>(quaternion_count) : std::nullopt;
}

bool is_truth_value(std::string_view text)
{
    return sdf_reads_as_false(text) || writes_sdf_default(sdf_kind::truth, "true", text);
}

std::string form_fault(pugi::xml_node pose, const std::optional<std::size_t> &count)
{
    const std::string_view degrees = pose.attribute("degrees").value();
    if(!count)
        return "has a rotation_format that is neither euler_rpy nor quat_xyzw";
    if(!is_truth_value(degrees))
        return "has a degrees attribute that is neither true nor false";
    if(*count == quaternion_count && !sdf_reads_as_false(degrees))
        return "is in degrees and has a quaternion, which has no unit of angle";
    return {};
}

// What keeps the numbers from being a pose, or an empty text.
std::string pose_fault(const std::optional<std::vector<double>> &numbers, std::size_t count)
{
    if(!numbers || !std::ranges::all_of(*numbers, [](double one) { return std::isfinite(one); }))
        return "holds something that is not a finite number";
    if(numbers->empty())
        return {};
    if(numbers->size() != count)
        return "needs " + std::to_string(count) + " numbers but has " + std::to_string(numbers->size());
    if(count == quaternion_count && all_zero(std::span(*numbers).last(4)))
        return "has a quaternion of zeros, which is no rotation";
    return {};
}

// The model stands beside no frame that its pose could name, and an inertial is measured in its link only. Whether another
// frame exists is known once every frame of the model is.
bool check_frame(pugi::xml_node pose, const sdf_input &in)
{
    const pugi::xml_attribute frame = pose.attribute("relative_to");
    const std::string named         = "'" + std::string(frame.value()) + "'";
    const std::string_view owner    = pose.parent().name();
    if(trim_xml_space(frame.value()).empty() || (owner != "model" && owner != "inertial"))
        return true;
    if(owner == "inertial")
        return refuse_pose(pose, diagnostic_code::unsupported_construct, "is measured in " + named + ", and the specification measures an inertial in its link only", in);
    bool ok = true;
    refuse_sdf_attribute(pose, frame, diagnostic_code::unknown_frame, "it names " + named + ", and no frame stands beside " + sdf_named(pose.parent()), in, ok);
    return ok;
}

// Six numbers, or seven with a quaternion. Blank text gives those of the identity.
std::optional<std::vector<double>> checked_numbers(pugi::xml_node pose, const sdf_input &in)
{
    const auto refuse = [&](diagnostic_code code, const std::string &fault)
    {
        refuse_pose(pose, code, fault, in);
        return std::nullopt;
    };
    const std::optional<std::size_t> count = pose_count(pose);
    if(const std::string fault = form_fault(pose, count); !fault.empty())
        return refuse(diagnostic_code::malformed_pose, fault);
    if(!check_sdf_text_whole(pose, diagnostic_code::malformed_pose, in))
        return std::nullopt;
    std::optional<std::vector<double>> numbers = sdf_numbers(element_text(pose));
    if(const std::string fault = pose_fault(numbers, *count); !fault.empty())
        return refuse(diagnostic_code::malformed_pose, fault);
    if(!check_frame(pose, in))
        return std::nullopt;
    if(numbers->empty())
        numbers = *count == euler_count ? std::vector<double>(euler_count, 0.0) : std::vector<double>{0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 1.0};
    return numbers;
}

std::variant<rpy<double>, quaternion<double>> rotation_in(std::span<const double> numbers)
{
    if(numbers.size() == quaternion_count)
        return quaternion<double>{.w = numbers[6], .x = numbers[3], .y = numbers[4], .z = numbers[5]};
    return rpy<double>{numbers[3], numbers[4], numbers[5]};
}

}

bool read_sdf_pose(pugi::xml_node owner, std::optional<authored_pose<double>> &out, const sdf_input &in)
{
    const pugi::xml_node pose = owner.child("pose");
    if(!pose)
        return true;
    const std::optional<std::vector<double>> numbers = checked_numbers(pose, in);
    if(!numbers)
        return false;
    const std::vector<double> &n = *numbers;
    const std::string frame(trim_xml_space(pose.attribute("relative_to").value()));
    out = authored_pose<double>{frame, {n[0], n[1], n[2]}, rotation_in(n), !sdf_reads_as_false(pose.attribute("degrees").value()), in.at(pose)};
    return true;
}

}
