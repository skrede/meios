#include "classify.h"
#include "read_axis.h"

#include "meios/records/joint_extras.h"

#include "meios/detail/foreign_capture.h"

#include <pugixml.hpp>

#include <span>
#include <cmath>
#include <limits>
#include <vector>
#include <optional>

namespace meios::detail
{

namespace
{

constexpr double infinity = std::numeric_limits<double>::infinity();

struct bound
{
    const char *name;
    double unbounded;
    bool open_below_zero;
    double joint_limits<double>::*value;
    bool joint_limits<double>::*defaulted;
};

// joint.sdf says of the effort alone that a negative one is not enforced. The velocity is read the same way, since the versions
// 1.8 and 1.9 write -1 as the default of both.
constexpr bound bounds[] = {
        {"lower", -infinity, false, &joint_limits<double>::lower, &joint_limits<double>::lower_defaulted},
        {"upper", infinity, false, &joint_limits<double>::upper, &joint_limits<double>::upper_defaulted},
        {"effort", infinity, true, &joint_limits<double>::effort, &joint_limits<double>::effort_defaulted},
        {"velocity", infinity, true, &joint_limits<double>::velocity, &joint_limits<double>::velocity_defaulted},
};

// Infinity is a value here, unlike anywhere else.
sdf_outcome read_bound(pugi::xml_node limit, const char *name, double &out, const sdf_input &in)
{
    const pugi::xml_node written                     = limit.child(name);
    const std::optional<std::vector<double>> numbers = sdf_numbers(element_text(written));
    if(!numbers || numbers->size() != 1 || !std::isinf(numbers->front()) || splits_sdf_text(written))
        return read_sdf_value(limit, name, std::span(&out, 1), in);
    out = numbers->front();
    return sdf_outcome::read;
}

}

bool read_sdf_limits(pugi::xml_node axis, joint_limits<double> &out, const sdf_input &in)
{
    const pugi::xml_node limit = axis.child("limit");
    bool ok                    = true;
    for(const bound &one : bounds)
    {
        double value              = one.unbounded;
        const sdf_outcome outcome = read_bound(limit, one.name, value, in);
        out.*one.value            = one.open_below_zero && value < 0.0 ? infinity : value;
        out.*one.defaulted        = outcome == sdf_outcome::absent;
        ok                        = outcome != sdf_outcome::refused && ok;
    }
    return ok;
}

}
