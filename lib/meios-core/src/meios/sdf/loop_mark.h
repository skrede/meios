#ifndef HPP_GUARD_MEIOS_SDF_LOOP_MARK_H
#define HPP_GUARD_MEIOS_SDF_LOOP_MARK_H

#include "sdf_detail.h"

#include <pugixml.hpp>

namespace meios::detail
{

// Whether the joint asks to close its loop, by <physics><simbody><must_be_loop_joint>. Only for a mark that was checked.
bool sdf_closes_first(pugi::xml_node joint);

// False after a refusal of a mark that is neither true nor false.
bool check_sdf_loop_mark(pugi::xml_node joint, const sdf_input &in);

// These two report at the mark, which has to be there.
void refuse_sdf_loop_mark(pugi::xml_node joint, const sdf_input &in);

void warn_sdf_loop_mark(pugi::xml_node joint, const sdf_input &in);

}

#endif
