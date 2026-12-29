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
    const std::string_view frame = pose.attribute("relative_to").value();
    if(!trim_xml_space(frame).empty())
        return refuse(diagnostic_code::unsupported_construct, "is measured in '" + std::string(frame) + "', and poses relative to a named frame are not supported yet");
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
    out                          = authored_pose<double>{{}, {n[0], n[1], n[2]}, rotation_in(n), !sdf_reads_as_false(pose.attribute("degrees").value()), in.at(pose)};
    return true;
}

bool check_sdf_pose(pugi::xml_node owner, const sdf_input &in)
{
    const pugi::xml_node pose = owner.child("pose");
    if(!pose)
        return true;
    const std::optional<std::vector<double>> numbers = checked_numbers(pose, in);
    if(!numbers)
        return false;
    // The last number of a quaternion is not zero here, and whatever it is, the rotation is the identity.
    if(!all_zero(std::span(*numbers).first(euler_count)))
        return refuse_pose(pose, diagnostic_code::unsupported_construct, "is not the identity, and other poses are not supported yet", in);
    return true;
}

}
