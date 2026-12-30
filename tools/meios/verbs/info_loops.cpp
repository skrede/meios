#include "info_loops.h"
#include "json_escape.h"
#include "label_escape.h"

#include "meios/records/loop_constraint.h"

#include <ostream>
#include <string_view>

namespace meios::cli
{

namespace
{

std::string_view loop_kind_name(loop_kind kind)
{
    switch(kind)
    {
        case loop_kind::fixed:  return "fixed";
        case loop_kind::hinge:  return "hinge";
        case loop_kind::slider: return "slider";
        case loop_kind::ball:   return "ball";
    }
    return "unknown";
}

}

void print_loops(const model<double> &robot, std::ostream &out)
{
    for(const loop_constraint<double> &loop : robot.loops)
        out << "loop: " << escape_ascii(loop.joint) << " (" << loop_kind_name(loop.kind) << ") between " << escape_ascii(loop.parent) << " and " << escape_ascii(loop.child) << '\n';
}

void write_loops_json(const model<double> &robot, std::ostream &out)
{
    out << '[';
    bool first = true;
    for(const loop_constraint<double> &loop : robot.loops)
    {
        out << (first ? "" : ",") << "{\"joint\":\"" << json_escape(loop.joint) << "\",\"kind\":\"" << loop_kind_name(loop.kind) << "\",\"parent\":\"" << json_escape(loop.parent)
            << "\",\"child\":\"" << json_escape(loop.child) << "\"}";
        first = false;
    }
    out << ']';
}

}
