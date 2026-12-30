#include "json_escape.h"
#include "label_escape.h"
#include "info_floating.h"

#include "meios/records/floating_root.h"

#include "meios/xacro/detail/numeric.h"

#include "meios/math/vector3.h"
#include "meios/math/rotations.h"

#include <string>
#include <ostream>

namespace meios::cli
{

namespace
{

std::string joined(const vector3<double> &at, char between)
{
    return detail::print_double(at.x) + between + detail::print_double(at.y) + between + detail::print_double(at.z);
}

std::string joined(const rpy<double> &turn, char between)
{
    return detail::print_double(turn.roll) + between + detail::print_double(turn.pitch) + between + detail::print_double(turn.yaw);
}

}

void print_floating_roots(const model<double> &robot, std::ostream &out)
{
    for(const floating_root<double> &root : robot.floating_roots)
        out << "floating_root: " << escape_ascii(root.link) << " at " << joined(root.initial.translation, ' ') << " rpy " << joined(root.initial.rotation, ' ') << '\n';
}

void write_floating_roots_json(const model<double> &robot, std::ostream &out)
{
    out << '[';
    bool first = true;
    for(const floating_root<double> &root : robot.floating_roots)
    {
        out << (first ? "" : ",") << "{\"link\":\"" << json_escape(root.link) << "\",\"initial\":{\"xyz\":[" << joined(root.initial.translation, ',') << "],\"rpy\":["
            << joined(root.initial.rotation, ',') << "]}}";
        first = false;
    }
    out << ']';
}

}
