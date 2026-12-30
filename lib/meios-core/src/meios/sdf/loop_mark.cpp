#include "walk.h"
#include "classify.h"
#include "loop_mark.h"

#include "meios/urdf/urdf_detail.h"

#include "meios/detail/foreign_capture.h"

#include "meios/diagnostic/level.h"
#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/diagnostic_code.h"

#include <pugixml.hpp>

#include <string>

namespace meios::detail
{

namespace
{

pugi::xml_node mark_of(pugi::xml_node joint)
{
    return joint.child("physics").child("simbody").child("must_be_loop_joint");
}

}

bool sdf_closes_first(pugi::xml_node joint)
{
    return !sdf_reads_as_false(element_text(mark_of(joint)));
}

bool check_sdf_loop_mark(pugi::xml_node joint, const sdf_input &in)
{
    const pugi::xml_node mark = mark_of(joint);
    bool ok                   = check_sdf_text_whole(mark, diagnostic_code::unsupported_construct, in);
    if(ok && !is_sdf_truth_value(element_text(mark)))
        report_structural(in.ctx, in.at(mark), diagnostic_code::unsupported_construct, "the <must_be_loop_joint> of " + sdf_named(joint) + " is neither true nor false", ok);
    return ok;
}

void refuse_sdf_loop_mark(pugi::xml_node joint, const sdf_input &in)
{
    bool unused = true;
    report_structural(in.ctx, in.at(mark_of(joint)), diagnostic_code::link_on_cycle,
                      sdf_named(joint) +
                              " is marked with <must_be_loop_joint>, but that cut cannot be honored together with the other joints: those judged before it leave its two "
                              "links in different trees",
                      unused);
}

void warn_sdf_loop_mark(pugi::xml_node joint, const sdf_input &in)
{
    in.ctx.log.log(level::warn, diagnostic_code::extension_ignored, in.at(mark_of(joint)),
                   "the mark <must_be_loop_joint> of " + sdf_named(joint) + " has no effect: no loop is left that could be cut there");
}

}
